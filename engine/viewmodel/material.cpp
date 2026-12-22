// The held skin's material on the CPU: its pictures read, its fine normal turned, and the light it
// sends back, term for term as viewmodel.wgsl's material look has them.
//
// ge:summary The held skin's material on the CPU: pictures read, normal turned, light worked out
// ge:keywords viewmodel material shade_material read_material bump_normal ggx env-brdf
// ge:skill render
// ge:test tests/viewmodel_material_test.cpp
#include "viewmodel/material.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/libm/libm.hpp"

namespace ge::viewmodel {

namespace libm = core::libm;

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kWrap = 0.25f;        // light.cpp's
constexpr float kRoughLeast = 0.08f;  // skin_material.wgsl's kSkinRoughLeast

float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

void cross3(const float a[3], const float b[3], float out[3]) {
  out[0] = a[1] * b[2] - a[2] * b[1];
  out[1] = a[2] * b[0] - a[0] * b[2];
  out[2] = a[0] * b[1] - a[1] * b[0];
}

void normalise(float v[3]) {
  const float len = std::sqrt(dot3(v, v));
  const float inv = len > 0 ? 1.0f / len : 0.0f;
  for (int k = 0; k < 3; ++k) v[k] *= inv;
}

float unit(float x) { return std::clamp(x, 0.0f, 1.0f); }

float power(float x, float y) {
  return x > 0 ? static_cast<float>(libm::pow(double(x), double(y))) : 0.0f;
}

float ease(float a, float b, float x) {
  const float t = unit((x - a) / (b - a));
  return t * t * (3 - 2 * t);
}

// Bytes 0..255 between the four texels nearest (u, v).
void blend_texel(const assets::Image& img, float u, float v, float out[4]) {
  const float x = (u - std::floor(u)) * float(img.width) - 0.5f;
  const float y = (v - std::floor(v)) * float(img.height) - 0.5f;
  const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
  const float tx = x - float(x0), ty = y - float(y0);
  auto at = [&](int i, int j) {
    const int w = img.width, h = img.height;
    return &img.rgba[(size_t((j % h + h) % h) * size_t(w) + size_t((i % w + w) % w)) * 4];
  };
  const uint8_t *a = at(x0, y0), *b = at(x0 + 1, y0), *c = at(x0, y0 + 1), *d = at(x0 + 1, y0 + 1);
  for (int k = 0; k < 4; ++k) {
    const float top = a[k] + (b[k] - a[k]) * tx, low = c[k] + (d[k] - c[k]) * tx;
    out[k] = top + (low - top) * ty;
  }
}

// An sRGB value between two bytes as light: straight between the two bytes' own.
float decode(float byte) {
  const float under = std::floor(byte);
  const float at = assets::srgb_to_linear(static_cast<uint8_t>(under));
  if (byte <= under) return at;
  return at + (assets::srgb_to_linear(static_cast<uint8_t>(under + 1)) - at) * (byte - under);
}

// surface.wgsl's surface_specular over 1/pi: the held unit's 1 is a white face lit white.
void highlight(const float f0[3], float rough, const float n[3], const float v[3], const float l[3],
               float out[3]) {
  out[0] = out[1] = out[2] = 0;
  const float nl = dot3(n, l);
  if (nl <= 0) return;
  const float nv = std::max(dot3(n, v), 1e-4f);
  float h[3] = {l[0] + v[0], l[1] + v[1], l[2] + v[2]};
  normalise(h);
  const float nh = std::max(dot3(n, h), 0.0f);
  const float a = rough * rough, a2 = a * a;
  const float dd = nh * nh * (a2 - 1) + 1;
  const float d = a2 / (dd * dd);
  const float vis =
      0.5f / (nl * std::sqrt(nv * nv * (1 - a2) + a2) + nv * std::sqrt(nl * nl * (1 - a2) + a2));
  const float k = 1 - unit(dot3(v, h));
  const float k5 = k * k * k * k * k;
  const float edge = unit(50 * f0[1]);
  for (int c = 0; c < 3; ++c) out[c] = d * vis * (f0[c] + (edge - f0[c]) * k5) * nl;
}

}  // namespace

MaterialPoint read_material(const Skin& skin, float u, float v) {
  MaterialPoint m;
  float t[4];
  if (!skin.image.rgba.empty()) {
    blend_texel(skin.image, u, v, t);
    for (int k = 0; k < 3; ++k) m.albedo[k] = decode(t[k]);
  }
  m.rough = skin.rough;
  m.metal = skin.metal;
  if (!skin.surface.rgba.empty()) {
    blend_texel(skin.surface, u, v, t);
    m.occ = t[0] / 255.0f;
    m.rough = t[1] / 255.0f;
    m.metal = t[2] / 255.0f;
  }
  if (!skin.normal.rgba.empty()) {
    blend_texel(skin.normal, u, v, t);
    const float x = (t[0] - 128.0f) / 127.0f, y = (t[1] - 128.0f) / 127.0f;
    m.bump[0] = x;
    m.bump[1] = y;
    m.bump[2] = std::sqrt(std::max(1.0f - x * x - y * y, 0.0f));
  }
  if (!skin.emissive.rgba.empty()) {
    blend_texel(skin.emissive, u, v, t);
    for (int k = 0; k < 3; ++k) m.emissive[k] = decode(t[k]) * skin.emissive_rgb[k];
  }
  return m;
}

void bump_normal(const float bump[3], const float n[3], const float e1[3], const float e2[3],
                 const float d1[2], const float d2[2], float out[3]) {
  float a[3], b[3];
  cross3(e2, n, a);
  cross3(n, e1, b);
  const float side = dot3(e1, a) < 0 ? -1.0f : 1.0f;
  float along_u[3], along_v[3];
  for (int k = 0; k < 3; ++k) {
    along_u[k] = (a[k] * d1[0] + b[k] * d2[0]) * side;
    along_v[k] = (a[k] * d1[1] + b[k] * d2[1]) * side;
  }
  const float most = std::max(dot3(along_u, along_u), dot3(along_v, along_v));
  if (!(most > 0)) {
    std::copy(n, n + 3, out);
    return;
  }
  const float s = 1 / std::sqrt(most);
  for (int k = 0; k < 3; ++k)
    out[k] = along_u[k] * (s * bump[0]) - along_v[k] * (s * bump[1]) + n[k] * bump[2];
  normalise(out);
}

void shade_material(const Lighting& l, const MaterialPoint& m, const float p[3], const float n[3],
                    const float face[3], float out[3]) {
  float v[3] = {-p[0], -p[1], -p[2]};
  normalise(v);
  const float rough = std::max(m.rough, kRoughLeast);
  float f0[3], diffuse[3], specular[3] = {0, 0, 0};
  for (int k = 0; k < 3; ++k) {
    f0[k] = 0.04f + (m.albedo[k] - 0.04f) * m.metal;
    diffuse[k] = l.ambient[k] * (0.8f + 0.2f * n[1]) * m.occ;
  }
  auto add = [&](const float dir[3], const float rgb[3], float atten) {
    const float wrap = (dot3(n, dir) + kWrap) / (1 + kWrap);
    if (wrap <= 0) return;
    float s[3];
    highlight(f0, rough, n, v, dir, s);
    const float over = unit(1 + 4 * dot3(face, dir));
    for (int k = 0; k < 3; ++k) {
      diffuse[k] += rgb[k] * atten * wrap;
      specular[k] += rgb[k] * atten * s[k] * over;
    }
  };
  add(l.toward, l.direct, 1.0f);
  for (int i = 0; i < l.count; ++i) {
    const HeldLight& h = l.lights[i];
    float d[3] = {h.at[0] - p[0], h.at[1] - p[1], h.at[2] - p[2]};
    const float a = light_falloff(std::sqrt(dot3(d, d)), h.range_m, h.radius_m);
    if (a <= 0) continue;
    normalise(d);
    add(d, h.rgb, a);
  }
  // The even light along the reflected ray, and the share of it that gets there and back.
  const float nv = std::max(dot3(n, v), 1e-4f);
  const float turn = 2 * dot3(n, v);
  const float r[3] = {n[0] * turn - v[0], n[1] * turn - v[1], n[2] * turn - v[2]};
  const float shape =
      (0.5f + 0.9f * ease(-0.7f, 0.9f, r[1])) * (1 - rough) + (0.8f + 0.2f * r[1]) * rough;
  const float past = unit(power(nv + m.occ, power(2, -16 * rough - 1)) - 1 + m.occ);
  const float over = unit(1 + 2 * dot3(r, face));
  const float seen = past * over * over;
  const float e0 = 1 - rough, e1 = 0.0425f - 0.0275f * rough, e2 = 1.04f - 0.572f * rough,
              e3 = 0.022f * rough - 0.04f;
  const float a004 = std::min(e0 * e0, power(2, -9.28f * nv)) * e0 + e1;
  const float scale = -1.04f * a004 + e2, bias = (1.04f * a004 + e3) * unit(50 * f0[1]);
  for (int k = 0; k < 3; ++k) {
    diffuse[k] = std::max(diffuse[k], l.floor * m.occ);
    specular[k] += std::max(l.ambient[k] * shape, l.floor) * seen * (f0[k] * scale + bias);
  }
  tone_held(l, diffuse, specular);
  for (int k = 0; k < 3; ++k)
    out[k] = m.albedo[k] * (1 - m.metal) * diffuse[k] + specular[k] + m.emissive[k];
}

}  // namespace ge::viewmodel
