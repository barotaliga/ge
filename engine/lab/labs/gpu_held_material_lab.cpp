// LAB `gpu-held-material`: A HELD WEAPON LIT AS A MATERIAL (render/viewmodel.hpp's material look),
// on the software adapter. A weapon turned and bevelled in code wears pictures painted in code: a
// brushed steel body with engraved lines, rivets and worn edges, a rubber grip cut in diamonds, a
// brass ring and a strip that glows past white. Named views: `reference`, the look on the CPU
// (viewmodel/material.hpp) beside the GPU's with their difference, a left hand's among them;
// `looks`, the same weapon by its colour alone, as a material, and as a material that reflects a
// room given as a cube, held right, centred and left; `far`, small on the screen with its pictures'
// mips. Checks: the GPU within the stated difference of the CPU, a left hand's picture the right
// hand's flipped, the room seen in it, no GPU error, no pipeline after the load. Without an adapter
// it notes that, with grey cards.
//
// ge:summary Lab: a held weapon's normal, roughness, metal and occlusion pictures lit on the GPU
// ge:keywords lab gpu viewmodel held weapon material normal-map orm roughness metalness occlusion
// ge:keywords reflection room cube left-hand centred reference compare emissive
// ge:skill render labs
// ge:test tests/viewmodel_material_test.cpp tests/render_material_maps_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "camera/to_view.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/lit_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/room_probe.hpp"
#include "render/shadows.hpp"
#include "render/viewmodel.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/place.hpp"
#include "viewmodel/raster.hpp"
#include "viewmodel/stage.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace vm = ge::viewmodel;
namespace ls = ge::lab::lit_scene;
namespace libm = ge::core::libm;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

constexpr float kTau = 6.28318531f;

// ── The weapon's pictures, painted in code ──

constexpr int kPaint = 512;

float hash(int x, int y) {
  const uint32_t h = (uint32_t(x) * 374761393u + uint32_t(y) * 668265263u) ^ 0x5bf03635u;
  const uint32_t g = (h ^ (h >> 13)) * 1274126177u;
  return static_cast<float>((g ^ (g >> 16)) & 0xffffu) / 65535.0f;
}

// Smooth noise over cells of `sx` by `sy` texels.
float noise(float x, float y, float sx, float sy) {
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

Paint paint(int x, int y) {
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

vm::Skin painted_skin() {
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
void body(vm::HeldModel& m, const std::vector<Ring>& rings, float cx, float cy, float cz, bool down,
          float v0, float v1, float across) {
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
void smooth(vm::HeldFrame& f) {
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

vm::HeldModel weapon() {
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

// ── Drawing it ──

struct Scene : ls::Scene {
  gr::HeldModels held;
  ge::gpu::Target resolved;
  wgpu::Texture depth;
  wgpu::TextureView depth_view;
  gr::RoomProbe room;
};

// A room as the probe's cube would hold it, `white` the frame's light off a white face: a warm
// lamp's panel and a cool window in dark walls, a lit floor, 4 m off all round.
void paint_room(ge::gpu::Device& d, Scene& s, float white) {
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
  dst.texture = s.room.cube;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kSize * 8;
  layout.rowsPerImage = kSize;
  const wgpu::Extent3D size{kSize, kSize, 6};
  d.queue.WriteTexture(&dst, texels.data(), texels.size() * 2, &layout, &size);
  s.rec.begin_frame(d);
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  gr::encode_room_probe_soften(s.room, s.pipelines, s.rec, enc);
  const wgpu::CommandBuffer buf = enc.Finish();
  d.queue.Submit(1, &buf);
}

gl::Picture shoot(ge::gpu::Device& d, Scene& s, const gr::FrameView& v, const gr::HeldDraw& draw,
                  double* ms = nullptr) {
  s.rec.begin_frame(d);
  gr::fill_uniforms(s.staged, v, s.w, s.h);
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  gr::prepare_sky(s.sky, v);
  gr::prepare_lights(d, s.lights, {}, v, s.w, s.h);
  gr::prepare_viewmodel(d, s.held, std::span<const gr::HeldDraw>(&draw, 1), v, s.w, s.h);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  gr::encode_viewmodel_resolved(s.held, s.pipelines, s.rec, e, s.resolved.view, s.depth_view, s.w,
                                s.h, s.frame);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, s.resolved);
  s.rec.wait(d);
  if (ms && s.rec.timed) {
    for (int i = 0; i < s.rec.stats.count; ++i) {
      const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
      if (p.name == "viewmodel.resolved") *ms = p.gpu_ms;
    }
  }
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

gl::Picture reference(const vm::HeldModel& gun, const vm::Placement& place,
                      const vm::Lighting& light, double fov_y, int w, int h) {
  const float black[3] = {0, 0, 0};
  vm::ViewTarget t = vm::make_target(w, h, 1, black);
  std::vector<float> p, n;
  vm::place_held(gun, place, 0, 0, 0, p, n);
  vm::DrawLit g;
  g.positions = p;
  g.normals = n;
  g.indices = gun.indices;
  g.uv = gun.uv;
  g.skin = &gun.skin;
  g.fov_y = fov_y;
  g.near_m = gr::kHeldNearM;
  g.mirror = place.mirror;
  vm::draw_lit(t, g, light);
  gl::Picture out{w, h, vm::resolve(t, 1.0)};
  for (size_t i = 0; i < t.depth.size(); ++i)
    out.rgba[i * 4 + 3] = t.depth[i] < std::numeric_limits<float>::infinity() ? 255 : 0;
  return out;
}

// The mean over the pixels both drew of the largest channel's difference, levels.
double apart(const gl::Picture& a, const gl::Picture& b, gl::Picture* heat = nullptr) {
  if (heat) *heat = gl::create_picture(a.width, a.height, {0, 0, 0});
  double sum = 0;
  size_t n = 0;
  for (size_t i = 0; i < a.rgba.size(); i += 4) {
    if (a.rgba[i + 3] < 128 || b.rgba[i + 3] < 128) continue;
    int most = 0;
    for (size_t k = 0; k < 3; ++k)
      most = std::max(most, std::abs(int(a.rgba[i + k]) - int(b.rgba[i + k])));
    if (heat)
      for (size_t k = 0; k < 3; ++k)
        heat->rgba[i + k] = static_cast<uint8_t>(std::min(255, most * 4));
    sum += most;
    ++n;
  }
  return n > 0 ? sum / static_cast<double>(n) : 0;
}

gl::Picture flipped(const gl::Picture& p) {
  gl::Picture out = p;
  for (int y = 0; y < p.height; ++y)
    for (int x = 0; x < p.width; ++x)
      std::copy_n(&p.rgba[size_t(y * p.width + x) * 4], 4,
                  &out.rgba[size_t(y * p.width + p.width - 1 - x) * 4]);
  return out;
}

gl::Picture sheet(const std::vector<gl::Picture>& panels, const std::vector<std::string>& labels,
                  int cols) {
  const int w = panels[0].width, h = panels[0].height, gap = 4;
  const int rows = (static_cast<int>(panels.size()) + cols - 1) / cols;
  gl::Picture out =
      gl::create_picture(cols * (w + gap) + gap, rows * (h + gap) + gap, {16, 17, 20});
  for (size_t i = 0; i < panels.size(); ++i) {
    const int x = gap + static_cast<int>(i % size_t(cols)) * (w + gap);
    const int y = gap + static_cast<int>(i / size_t(cols)) * (h + gap);
    gl::blit(out, panels[i], x, y);
    gl::fill_rect(out, x, y, gl::text_width(labels[i], 1) + 6, 12, {0, 0, 0, 150});
    gl::draw_text(out, x + 3, y + 2, labels[i], {240, 240, 240}, 1);
  }
  return out;
}

// How far the GPU's look may be from the CPU's, levels: the GPU widens the roughness where the
// normals turn quickly and reads mips where the pictures shrink, which the CPU does not.
constexpr double kReferenceMost = 8.0;
constexpr double kFlippedMost = 1.0;

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = static_cast<uint32_t>(lab.arg_num("height"));
  const vm::HeldModel gun = weapon();
  lab.metric("weapon.triangles", static_cast<double>(gun.indices.size()) / 3, "count");
  auto device = ge::gpu::create_device({.label = "gpu-held-material", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"reference", "looks", "far"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  Scene s;
  const gr::Surface surfaces[] = {gr::Surface{.albedo = {0.4f, 0.4f, 0.4f}}};
  const vm::HeldModel models[] = {gun};
  auto more = [&] {
    gr::HeldSettings settings;
    settings.resolved = true;
    gr::create_room_probe(d, s.pipelines, s.room, gr::kRoomProbeSize, true);
    return gr::create_viewmodel(d, s.pipelines, s.held, s.layout, models, settings);
  };
  const std::vector<gr::Instance> props = {ls::at(ls::kCx, 0, ls::kCz + 9, 1, 1, 1, 0, 0)};
  if (!ls::make_scene(d, s, surfaces, props, w, h, "gpu-held-material", more)) {
    lab.fail("the held material's pipelines did not build",
             "Read the gpu: lines above. Skill: render.");
    return;
  }
  s.resolved = ge::gpu::create_target(d, "gpu-held-material.resolved", w, h);
  s.depth = gr::make_texture(d, "gpu-held-material.depth", w, h, 1, gr::kDepthFormat,
                             wgpu::TextureUsage::RenderAttachment);
  s.depth_view = s.depth.CreateView();

  ge::camera::Pose view;
  view.eye = {0, 1.6, 0};
  view.fov_y = ge::camera::fov_y_of(90.0 * ge::core::kPi / 180.0, 16.0 / 9.0);
  gr::FrameView fv;
  ge::camera::to_frame_view(view, fv);
  const int iw = static_cast<int>(w), ih = static_cast<int>(h);
  constexpr double kLens = 0.9;
  constexpr double kWhiteLux = 1000;

  // The weapon turned a little across the view, `x`, `y` and `z` m from the eye.
  auto held_at = [&](double x, double y, double z, double turn, bool mirror) {
    vm::Placement p;
    const double c = libm::cos(turn), t = libm::sin(turn);
    const double m[12] = {c, 0, t, x, 0, 1, 0, y, -t, 0, c, z};
    std::copy(m, m + 12, p.m);
    p.mirror = mirror;
    return p;
  };
  const vm::Placement right = held_at(0.16, -0.17, 0.42, -0.35, false);
  auto light_of = [&](vm::StageLight kind, bool mirror) {
    const float muzzle[3] = {0.1f, -0.15f, 0.9f};
    const float grip[3] = {mirror ? -0.16f : 0.16f, -0.17f, 0.42f};
    const vm::StageLights l = vm::stage_lights(kind, view, muzzle);
    vm::Lighting light = vm::light_held(l.probe, l.lights, view, grip, l.floor);
    if (mirror) vm::mirror_lighting(light);
    return light;
  };
  auto draw_of = [&](const vm::Lighting& light, const vm::Placement& place, bool material) {
    gr::HeldDraw g;
    g.now = g.last = place;
    g.fov_y = kLens;
    g.light = light;
    g.white_lux = kWhiteLux;
    g.material = material;
    g.smooth = true;
    return g;
  };

  // 1. The CPU's look, the GPU's and their difference; a left hand's too.
  {
    std::vector<gl::Picture> panels;
    std::vector<std::string> labels;
    double worst = 0;
    for (const vm::StageLight kind :
         {vm::StageLight::day, vm::StageLight::torch, vm::StageLight::coloured}) {
      for (const bool mirror : {false, true}) {
        if (mirror && kind != vm::StageLight::torch) continue;
        vm::Placement place = right;
        place.mirror = mirror;
        const vm::Lighting light = light_of(kind, mirror);
        const gl::Picture cpu = reference(gun, place, light, kLens, iw, ih);
        const gl::Picture gpu = shoot(d, s, fv, draw_of(light, place, true));
        gl::Picture heat;
        const double off = apart(cpu, gpu, &heat);
        worst = std::max(worst, off);
        const std::string name =
            std::string(vm::stage_light_name(kind)) + (mirror ? ", left hand" : "");
        panels.insert(panels.end(), {cpu, gpu, heat});
        labels.insert(labels.end(),
                      {"CPU " + name, "GPU " + name, "DIFF x4 MEAN " + fixed(off, 2)});
      }
    }
    lab.metric("reference.worst-mean", worst, "levels", Det::measured);
    lab.shot({"reference",
              "THE MATERIAL BESIDE ITS CPU REFERENCE",
              "A steel, rubber and brass weapon with a glowing strip by day, by a torch (in either "
              "hand) and between two coloured lamps: the CPU's material look, the GPU's, and their "
              "difference times four.",
              "each pair alike: engraved lines and rivets standing out of the steel, a cut rubber "
              "grip, brass rings, a bright strip; the difference only along edges and far detail",
              {{"stated", "mean <= " + fixed(kReferenceMost, 0) + " levels"}}},
             sheet(panels, labels, 3), Det::measured);
    if (worst > kReferenceMost) {
      lab.fail(
          "the GPU's material is past the stated difference from the CPU's (mean " +
              fixed(worst, 2) + " levels)",
          "Compare viewmodel.wgsl's material blocks with viewmodel/material.cpp. Skill: render.");
    }
  }

  // 2. The looks: by its colour, as a material, as a material in a room; right, centred, left.
  {
    paint_room(d, s,
               static_cast<float>(kWhiteLux * s.staged.world[1] / (gr::kSunLux * ge::core::kPi)));
    const vm::Placement centre = held_at(0, -0.2, 0.36, 0, false);
    vm::Placement left = right;
    left.mirror = true;
    std::vector<gl::Picture> panels;
    std::vector<std::string> labels;
    vm::Lighting light = light_of(vm::StageLight::day, false);
    light.gloss = 0.35f;
    const struct {
      const char* name;
      const vm::Placement* place;
    } hands[] = {{"RIGHT", &right}, {"CENTRED", &centre}, {"LEFT", &left}};
    gl::Picture lit[3][3];
    for (int look = 0; look < 3; ++look) {
      gr::set_viewmodel_probe(d, s.held, look == 2 ? &s.room.cube_view : nullptr);
      for (int k = 0; k < 3; ++k) {
        vm::Lighting l = light;
        if (hands[k].place->mirror) vm::mirror_lighting(l);
        double ms = std::numeric_limits<double>::quiet_NaN();
        const gr::HeldDraw draw = draw_of(l, *hands[k].place, look > 0);
        if (k == 0) (void)shoot(d, s, fv, draw);  // timed once the driver has met it
        lit[look][k] = shoot(d, s, fv, draw, &ms);
        if (k == 0) {
          const char* const names[] = {"gpu-ms.colour", "gpu-ms.material", "gpu-ms.room"};
          lab.metric(names[look], ms, "ms", Det::measured);
        }
        panels.push_back(lit[look][k]);
        const char* const looks[] = {"COLOUR ALONE, ", "MATERIAL, ", "MATERIAL IN A ROOM, "};
        labels.push_back(std::string(looks[look]) + hands[k].name);
      }
    }
    gr::set_viewmodel_probe(d, s.held, nullptr);
    lab.shot({"looks",
              "ONE WEAPON, THREE LOOKS, THREE PLACES",
              "The weapon by day: by its colour alone (HeldDraw::material off, as a classic look "
              "draws it), as a material reflecting the light it stands in, and as a material in a "
              "room with a warm lamp overhead and a cool window to the left; held right, centred "
              "and left.",
              "top flat and painted; middle steel with cut lines and rivets that catch the light; "
              "bottom the lamp and the window in the steel. In the left hand "
              "the light and the window stay where they are in the world",
              {{"light", "day"}}},
             sheet(panels, labels, 3), Det::measured);
    // The same light in the gun's own frame: a left hand's picture is the right one's flipped.
    const gl::Picture other = shoot(d, s, fv, draw_of(light, left, true));
    const double mirrored = apart(flipped(lit[1][0]), other);
    const double changed = apart(lit[0][0], lit[1][0]), room = apart(lit[1][0], lit[2][0]);
    lab.metric("looks.left-from-right", mirrored, "levels", Det::measured);
    lab.metric("looks.material-from-colour", changed, "levels", Det::measured);
    lab.metric("looks.room-from-material", room, "levels", Det::measured);
    if (mirrored > kFlippedMost) {
      lab.fail("the left hand's weapon is not the right hand's flipped (mean " +
                   fixed(mirrored, 2) + " levels apart)",
               "Check skin_normal's side in wgsl/skin_material.wgsl. Skill: render.");
    }
    if (!(changed > 4 && room > 2)) {
      lab.fail("the material or the room does not show (" + fixed(changed, 1) + " and " +
                   fixed(room, 1) + " levels)",
               "Check upload_materials and set_viewmodel_probe. Skill: render.");
    }
  }

  // 3. Far off: the pictures' mips.
  {
    const vm::Placement far = held_at(0.5, -0.3, 2.4, -0.9, false);
    const vm::Lighting light = light_of(vm::StageLight::day, false);
    lab.shot({"far",
              "SMALL ON THE SCREEN",
              "The same weapon 2.4 m off, where a texel is far smaller than a pixel: by its colour "
              "alone, and as a material through its pictures' mips.",
              "on the right a smooth sheen with no bright specks",
              {{"distance", "2.4 m"}}},
             sheet({shoot(d, s, fv, draw_of(light, far, false)),
                    shoot(d, s, fv, draw_of(light, far, true))},
                   {"COLOUR ALONE", "MATERIAL"}, 2),
             Det::measured);
  }

  const uint32_t errors = d.errors.load();
  lab.metric("gpu-errors", errors, "count");
  if (errors != 0 || d.pipelines_after_load != 0) {
    lab.fail(
        std::to_string(errors) + " GPU errors, " + std::to_string(d.pipelines_after_load) +
            " pipelines made after the load",
        "Read the gpu: lines above; every pipeline belongs in create_viewmodel. Skill: render.");
  }
}

const gl::LabSpec kSpec{
    "gpu-held-material",
    gl::LabKind::picture,
    "engine",
    "engine/render/wgsl/skin_material.wgsl",
    "render",
    "Does a held weapon with normal, roughness, metal and occlusion pictures read as the materials "
    "it is made of, in either hand, reflecting the room it is in?",
    {
        {"width", "640", "each view's width, px"},
        {"height", "360", "each view's height, px"},
    },
    "--width=320 --height=180",
    run,
};
GE_LAB(kSpec);

}  // namespace
