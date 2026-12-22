// THE MATERIAL LABS' WEAPON (shared by `gpu-held-material` and `gpu-morph-material`): a weapon
// turned and bevelled in code that wears pictures painted in code (a brushed steel body with
// engraved lines, rivets and worn edges, a rubber grip cut in diamonds, a brass ring and a strip
// that glows past white), and a room painted into a probe's cube for it to reflect.
//
// ge:summary The material labs' weapon and its painted pictures, and the room it reflects
// ge:keywords lab material weapon painted normal roughness metalness emissive room cube
// ge:keywords painted_skin paint_room
// ge:skill render labs
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/room_probe.hpp"
#include "viewmodel/held.hpp"

namespace ge::lab::material_weapon {

namespace gr = ge::render;
namespace vm = ge::viewmodel;
namespace libm = ge::core::libm;

inline constexpr float kTau = 6.28318531f;

// ── The weapon's pictures, painted in code ──

inline constexpr int kPaint = 512;

inline float hash(int x, int y) {
  const uint32_t h = (uint32_t(x) * 374761393u + uint32_t(y) * 668265263u) ^ 0x5bf03635u;
  const uint32_t g = (h ^ (h >> 13)) * 1274126177u;
  return static_cast<float>((g ^ (g >> 16)) & 0xffffu) / 65535.0f;
}

// Smooth noise over cells of `sx` by `sy` texels.
inline float noise(float x, float y, float sx, float sy) {
  const float u = x / sx, v = y / sy;
  const int i = int(std::floor(u)), j = int(std::floor(v));
  float a = u - float(i), b = v - float(j);
  a = a * a * (3 - 2 * a);
  b = b * b * (3 - 2 * b);
  const float top = hash(i, j) + (hash(i + 1, j) - hash(i, j)) * a;
  const float low = hash(i, j + 1) + (hash(i + 1, j + 1) - hash(i, j + 1)) * a;
  return top + (low - top) * b;
}

// The rows of the pictures: steel (0 .. 0.6), rubber (0.6 .. 0.82), brass (.. 0.92), glow (.. 1).
struct Paint {
  float height = 0;
  float rgb[3] = {0, 0, 0};  // sRGB, 0..255
  float rough = 0.5f, metal = 0, occ = 1, glow = 0;
};

inline Paint paint(int x, int y) {
  Paint p;
  const float fx = float(x), fy = float(y), v = fy / kPaint;
  auto rgb = [&](float r, float g, float b, float k) {
    p.rgb[0] = r * k;
    p.rgb[1] = g * k;
    p.rgb[2] = b * k;
  };
  if (v < 0.6f) {
    p.metal = 1;
    const float brushed = noise(fx, fy, 60, 1.5f);
    const float patch = noise(fx, fy, 70, 50);
    p.rough = 0.24f + 0.16f * brushed + 0.16f * patch;
    p.height = brushed * 0.12f;
    rgb(150, 154, 162, 0.86f + 0.2f * patch);
    // Engraved lines round it, and a line of rivets between them.
    const float at = std::fmod(fx, 128.0f);
    const float cut = std::max(0.0f, 1 - std::fabs(at - 64) / 3.0f);
    const float along = std::max(0.0f, 1 - std::fabs(std::fmod(fy, 102.0f) - 51) / 2.5f);
    const float deep = std::max(cut, along);
    p.height -= 3 * deep;
    p.occ = 1 - 0.75f * deep;
    p.rough += 0.35f * deep;
    for (float& c : p.rgb) c *= 1 - 0.5f * deep;
    const float dx = at - 20, dy = std::fmod(fy, 51.0f) - 25;
    const float r = std::sqrt(dx * dx + dy * dy);
    if (r < 7) p.height += 2.5f * std::sqrt(1 - r * r / 49);
    if (r > 6 && r < 10) p.occ *= 0.55f + 0.1f * (r - 6);
  } else if (v < 0.82f) {
    p.rough = 0.72f + 0.1f * noise(fx, fy, 5, 5);
    const float a = std::fabs(std::fmod(fx + fy, 18.0f) - 9) / 9;
    const float b = std::fabs(std::fmod(fx - fy + 1800, 18.0f) - 9) / 9;
    p.height = 3 * std::min(a, b);
    p.occ = 0.45f + 0.55f * std::min(1.0f, 2 * std::min(a, b));
    rgb(46, 42, 40, 0.9f + 0.3f * noise(fx, fy, 30, 30));
  } else if (v < 0.92f) {
    p.metal = 1;
    p.rough = 0.18f + 0.2f * noise(fx, fy, 24, 12);
    rgb(214, 168, 88, 1);
  } else {
    p.rough = 0.4f;
    rgb(30, 60, 70, 1);
    p.glow = 1;
  }
  return p;
}

inline vm::Skin painted_skin() {
  vm::Skin s;
  const size_t n = size_t{kPaint} * kPaint;
  for (ge::assets::Image* i : {&s.image, &s.normal, &s.surface, &s.emissive}) {
    i->width = i->height = kPaint;
    i->rgba.assign(n * 4, 255);
  }
  auto byte = [](float v) {
    return static_cast<uint8_t>(std::floor(std::clamp(v, 0.0f, 255.0f) + 0.5f));
  };
  std::vector<Paint> all(n);
  for (int y = 0; y < kPaint; ++y)
    for (int x = 0; x < kPaint; ++x) all[size_t(y) * kPaint + size_t(x)] = paint(x, y);
  auto height = [&](int x, int y) {
    return all[size_t(std::clamp(y, 0, kPaint - 1)) * kPaint + size_t((x + kPaint) % kPaint)]
        .height;
  };
  for (int y = 0; y < kPaint; ++y) {
    for (int x = 0; x < kPaint; ++x) {
      const size_t at = size_t(y) * kPaint + size_t(x);
      const Paint& p = all[at];
      const float dx = (height(x + 1, y) - height(x - 1, y)) * 0.25f;
      const float dy = (height(x, y + 1) - height(x, y - 1)) * 0.25f;  // down the picture
      const float len = std::sqrt(dx * dx + dy * dy + 1);
      uint8_t* c = &s.image.rgba[at * 4];
      uint8_t* t = &s.normal.rgba[at * 4];
      uint8_t* o = &s.surface.rgba[at * 4];
      uint8_t* e = &s.emissive.rgba[at * 4];
      for (size_t k = 0; k < 3; ++k) c[k] = byte(p.rgb[k]);
      t[0] = byte(128 - 127 * dx / len);
      t[1] = byte(128 + 127 * dy / len);
      o[0] = byte(p.occ * 255);
      o[1] = byte(p.rough * 255);
      o[2] = byte(p.metal * 255);
      e[0] = byte(p.glow * 90);
      e[1] = byte(p.glow * 230);
      e[2] = byte(p.glow * 255);
    }
  }
  s.emissive_rgb[0] = s.emissive_rgb[1] = s.emissive_rgb[2] = 4;
  return s;
}

// ── The weapon: rings joined along an axis, each ring's outline a rounded box or a circle ──

struct Ring {
  float z, x, y, round;  // along the axis; half the width and the height; the corners' radius
};

// A body of `rings` from back to front about (cx, cy), turned down by `down` (0: along +z, 1: along
// -y), reading the rows v0 .. v1 of the pictures.
inline void body(vm::HeldModel& m, const std::vector<Ring>& rings, float cx, float cy, float cz,
                 bool down, float v0, float v1, float across) {
  constexpr int kSide = 32;
  vm::HeldFrame& f = m.frames[0];
  auto point = [&](const Ring& r, int s, float out[3]) {
    // Round the outline by angle: a rounded box's corner arcs, a circle where the round is whole.
    const float a = kTau * (float(s) + 0.5f) / kSide;
    const auto c = static_cast<float>(libm::cos(a)), d = static_cast<float>(libm::sin(a));
    const float px = (c < 0 ? -1.0f : 1.0f) * (r.x - r.round) + c * r.round;
    const float py = (d < 0 ? -1.0f : 1.0f) * (r.y - r.round) + d * r.round;
    out[0] = cx + px;
    out[1] = down ? cy - r.z : cy + py;
    out[2] = down ? cz + py : cz + r.z;
  };
  for (size_t i = 0; i + 1 < rings.size(); ++i) {
    for (int s = 0; s < kSide; ++s) {
      float q[4][3];
      point(rings[i], s, q[0]);
      point(rings[i], s + 1, q[1]);
      point(rings[i + 1], s + 1, q[2]);
      point(rings[i + 1], s, q[3]);
      const uint32_t base = m.vertex_count();
      float nrm[3];
      {
        const float a[3] = {q[2][0] - q[0][0], q[2][1] - q[0][1], q[2][2] - q[0][2]};
        const float b[3] = {q[3][0] - q[1][0], q[3][1] - q[1][1], q[3][2] - q[1][2]};
        nrm[0] = a[1] * b[2] - a[2] * b[1];
        nrm[1] = a[2] * b[0] - a[0] * b[2];
        nrm[2] = a[0] * b[1] - a[1] * b[0];
      }
      // Outward: away from the body's own axis at this ring (or along it, a cap).
      const float mid = 0.5f * (rings[i].z + rings[i + 1].z);
      const float axis[3] = {cx, down ? cy - mid : cy, down ? cz : cz + mid};
      float out = 0;
      for (int k = 0; k < 3; ++k)
        out += nrm[k] * (0.25f * (q[0][k] + q[1][k] + q[2][k] + q[3][k]) - axis[k]);
      if (std::fabs(out) < 1e-9f)
        out = nrm[down ? 1 : 2] * (i == 0 ? (down ? 1.0f : -1.0f) : (down ? -1.0f : 1.0f));
      const bool flip = out < 0;
      const float len = std::sqrt(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
      if (len <= 0) continue;
      for (int c = 0; c < 4; ++c) {
        f.positions.insert(f.positions.end(), q[c], q[c] + 3);
        for (float k : nrm) f.normals.push_back(k / len * (flip ? -1.0f : 1.0f));
        const float u = (c == 2 || c == 3 ? rings[i + 1].z : rings[i].z) * across;
        const float v = v0 + (v1 - v0) * float(c == 1 || c == 2 ? s + 1 : s) / kSide;
        m.uv.insert(m.uv.end(), {u, v});
      }
      const uint32_t front[6] = {0, 1, 2, 0, 2, 3}, back[6] = {0, 2, 1, 0, 3, 2};
      for (uint32_t k : flip ? back : front) m.indices.push_back(base + k);
    }
  }
}

// The vertices at one place whose faces turn by less than 50 degrees share their normals.
inline void smooth(vm::HeldFrame& f) {
  const std::vector<float> n = f.normals;
  const size_t count = n.size() / 3;
  for (size_t i = 0; i < count; ++i) {
    float sum[3] = {0, 0, 0};
    for (size_t j = 0; j < count; ++j) {
      float d2 = 0, along = 0;
      for (size_t k = 0; k < 3; ++k) {
        const float d = f.positions[i * 3 + k] - f.positions[j * 3 + k];
        d2 += d * d;
        along += n[i * 3 + k] * n[j * 3 + k];
      }
      if (d2 > 1e-10f || along < 0.64f) continue;
      for (size_t k = 0; k < 3; ++k) sum[k] += n[j * 3 + k];
    }
    const float len = std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
    for (size_t k = 0; k < 3 && len > 0; ++k) f.normals[i * 3 + k] = sum[k] / len;
  }
}

inline vm::HeldModel weapon() {
  vm::HeldModel m;
  m.frames.resize(1);
  const float bevel = 0.004f;
  auto box = [&](float x, float y, float z0, float z1, float r) {
    return std::vector<Ring>{{z0, 0.0005f, 0.0005f, 0.0005f}, {z0, x - bevel, y - bevel, r},
                             {z0 + bevel, x, y, r},           {z1 - bevel, x, y, r},
                             {z1, x - bevel, y - bevel, r},   {z1, 0.0005f, 0.0005f, 0.0005f}};
  };
  constexpr float kRowSteel = 0.59f, kRowRubber = 0.81f, kRowBrass = 0.91f;
  body(m, box(0.034f, 0.045f, -0.14f, 0.18f, 0.014f), 0, 0.02f, 0, false, 0.01f, kRowSteel, 3);
  body(m,
       {{0.18f, 0.022f, 0.022f, 0.022f},
        {0.44f, 0.022f, 0.022f, 0.022f},
        {0.445f, 0.027f, 0.027f, 0.027f},
        {0.49f, 0.027f, 0.027f, 0.027f},
        {0.495f, 0.023f, 0.023f, 0.023f},
        {0.495f, 0.012f, 0.012f, 0.012f}},
       0, 0.03f, 0, false, 0.01f, kRowSteel, 3);
  body(m, box(0.03f, 0.03f, 0.21f, 0.225f, 0.03f), 0, 0.03f, 0, false, 0.83f, kRowBrass, 3);
  body(m, box(0.03f, 0.03f, 0.40f, 0.412f, 0.03f), 0, 0.03f, 0, false, 0.83f, kRowBrass, 3);
  body(m, box(0.007f, 0.004f, -0.09f, 0.12f, 0.003f), 0, 0.067f, 0, false, 0.93f, 0.99f, 3);
  body(m, box(0.019f, 0.026f, 0.0f, 0.13f, 0.012f), 0, -0.02f, -0.05f, true, 0.62f, kRowRubber, 4);
  body(m, box(0.026f, 0.017f, 0.24f, 0.39f, 0.012f), 0, -0.008f, 0, false, 0.62f, kRowRubber, 4);
  smooth(m.frames[0]);
  m.skin = painted_skin();
  vm::find_muzzle(m);
  return m;
}

// A room as the probe's cube would hold it, `white` the frame's light off a white face: a warm
// lamp's panel and a cool window in dark walls, a lit floor, 4 m off all round.
inline void paint_room(ge::gpu::Device& d, gr::RoomProbe& probe, ge::gpu::PipelineSet& pipelines,
                       gr::FrameRecorder& rec, float white) {
  constexpr uint32_t kSize = gr::kRoomProbeSize;
  std::vector<uint16_t> texels;
  texels.reserve(size_t{kSize} * kSize * 24);
  for (int face = 0; face < 6; ++face) {
    for (uint32_t y = 0; y < kSize; ++y) {
      for (uint32_t x = 0; x < kSize; ++x) {
        const float u = (float(x) + 0.5f) / kSize, v = (float(y) + 0.5f) / kSize;
        float rgb[3] = {0.16f, 0.15f, 0.14f};
        if (face == 2) {  // overhead: a warm panel
          const bool panel = std::fabs(u - 0.5f) < 0.18f && std::fabs(v - 0.5f) < 0.32f;
          for (size_t k = 0; k < 3; ++k) rgb[k] = panel ? (k == 2 ? 3.4f : k == 1 ? 5 : 6) : 0.2f;
        } else if (face == 3) {
          for (float& c : rgb) c = 0.3f;
        } else {
          for (float& c : rgb) c *= 1.4f - v;
          if (face == 1 && std::fabs(u - 0.4f) < 0.2f && v > 0.2f && v < 0.6f) {  // a window
            const bool bar = std::fabs(u - 0.4f) < 0.012f || std::fabs(v - 0.4f) < 0.012f;
            if (!bar) rgb[0] = 1.8f, rgb[1] = 2.6f, rgb[2] = 3.6f;
          }
        }
        for (const float c : rgb) texels.push_back(gr::float_to_half(c * white));
        texels.push_back(gr::float_to_half(4.0f));
      }
    }
  }
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = probe.cube;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kSize * 8;
  layout.rowsPerImage = kSize;
  const wgpu::Extent3D size{kSize, kSize, 6};
  d.queue.WriteTexture(&dst, texels.data(), texels.size() * 2, &layout, &size);
  rec.begin_frame(d);
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  gr::encode_room_probe_soften(probe, pipelines, rec, enc);
  const wgpu::CommandBuffer buf = enc.Finish();
  d.queue.Submit(1, &buf);
}

}  // namespace ge::lab::material_weapon
