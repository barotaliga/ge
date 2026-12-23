// The held model's CPU raster: the near-plane clip, the perspective-correct triangle fill with
// its depth test and per-pixel light, and the resolve to sRGB bytes.
//
// ge:summary The held model's CPU raster: near clip, triangle fill, per-pixel light, resolve
// ge:keywords viewmodel raster draw_lit resolve make_target clear_depth place_held srgb-table
// ge:skill render labs
// ge:test tests/viewmodel_raster_test.cpp
#include "viewmodel/raster.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "core/libm/libm.hpp"
#include "viewmodel/material.hpp"
#include "viewmodel/place.hpp"

namespace ge::viewmodel {

namespace libm = core::libm;

namespace {

constexpr float kInf = std::numeric_limits<float>::infinity();

// A vertex on its way to the screen: view position, normal, and its colour or its uv.
struct Vert {
  float p[3], n[3], a[3];
};

Vert lerp_vert(const Vert& x, const Vert& y, float t) {
  Vert o;
  for (int k = 0; k < 3; ++k) {
    o.p[k] = x.p[k] + (y.p[k] - x.p[k]) * t;
    o.n[k] = x.n[k] + (y.n[k] - x.n[k]) * t;
    o.a[k] = x.a[k] + (y.a[k] - x.a[k]) * t;
  }
  return o;
}

// The polygon cut to z >= near: at most four vertices from three.
int clip_near(const Vert in[3], float near_m, Vert out[4]) {
  int n = 0;
  for (int i = 0; i < 3; ++i) {
    const Vert& a = in[i];
    const Vert& b = in[(i + 1) % 3];
    const bool ain = a.p[2] >= near_m, bin = b.p[2] >= near_m;
    if (ain) out[n++] = a;
    if (ain != bin) out[n++] = lerp_vert(a, b, (near_m - a.p[2]) / (b.p[2] - a.p[2]));
  }
  return n;
}

// The sRGB curve from linear 0..1 in kSteps steps, built once with the engine's libm.
constexpr int kSteps = 4096;
const std::array<uint8_t, kSteps + 1>& srgb_table() {
  static const std::array<uint8_t, kSteps + 1> table = [] {
    std::array<uint8_t, kSteps + 1> t{};
    for (int i = 0; i <= kSteps; ++i) {
      const double x = double(i) / kSteps;
      const double s = x <= 0.0031308 ? 12.92 * x : 1.055 * libm::pow(x, 1.0 / 2.4) - 0.055;
      t[i] = static_cast<uint8_t>(std::lround(s * 255.0));
    }
    return t;
  }();
  return table;
}

struct Screen {
  float x, y, inv_z;
};

// What a draw reads once for all its triangles.
struct Look {
  const DrawLit& d;
  const Lighting& light;
  const assets::Image* img = nullptr;  // null: `colour`, or grey
  bool glow = false, material = false;
};

Look look_of(const DrawLit& d, const Lighting& light) {
  Look look{d, light};
  if (!d.skin || d.skin->image.rgba.empty() || d.uv.size() < 2) return look;
  look.img = &d.skin->image;
  look.glow = !d.skin->glow.empty();
  look.material = d.material && d.skin->has_material();
  return look;
}

Vert corner(const Look& look, uint32_t i) {
  Vert v{};
  std::copy_n(&look.d.positions[size_t(i) * 3], 3, v.p);
  std::copy_n(&look.d.normals[size_t(i) * 3], 3, v.n);
  if (look.img) {
    std::copy_n(&look.d.uv[size_t(i) * 2], 2, v.a);
  } else if (look.d.colour.size() >= size_t(i) * 3 + 3) {
    std::copy_n(&look.d.colour[size_t(i) * 3], 3, v.a);
  } else {
    std::fill_n(v.a, 3, 0.6f);
  }
  return v;
}

// A triangle's two edges from its first corner, and its coordinates' changes along them.
struct Edges {
  float e1[3], e2[3], d1[2], d2[2];
};

Edges edges_of(const Vert v[3]) {
  Edges e;
  for (int k = 0; k < 3; ++k) {
    e.e1[k] = v[1].p[k] - v[0].p[k];
    e.e2[k] = v[2].p[k] - v[0].p[k];
  }
  for (int k = 0; k < 2; ++k) {
    e.d1[k] = v[1].a[k] - v[0].a[k];
    e.d2[k] = v[2].a[k] - v[0].a[k];
  }
  return e;
}

// The front is the side e1 x e2 points to; the eye sits at the origin.
bool faces_eye(const Edges& e, const float at[3]) {
  float toward = 0;  // the triple product of the edges and the corner
  for (int k = 0; k < 3; ++k) {
    const int l = (k + 1) % 3, m = (k + 2) % 3;
    toward += (e.e1[l] * e.e2[m] - e.e1[m] * e.e2[l]) * at[k];
  }
  return toward < 0;
}

// The light leaving the point `q` (its normal unit) of a triangle, the held unit, into `out`.
void shade_point(const Look& look, const Vert& q, const Edges& e, float out[3]) {
  if (look.material) {
    const MaterialPoint m = read_material(*look.d.skin, q.a[0], q.a[1]);
    float n[3];
    bump_normal(m.bump, q.n, e.e1, e.e2, e.d1, e.d2, n);
    return shade_material(look.light, m, q.p, n, q.n, out);
  }
  float base[3] = {q.a[0], q.a[1], q.a[2]};
  float shine = 1;
  if (look.img) {
    const Skin& skin = *look.d.skin;
    const uint8_t* px8 = assets::texel(*look.img, q.a[0], q.a[1]);
    for (int k = 0; k < 3; ++k) base[k] = assets::srgb_to_linear(px8[k]);
    const size_t ti = size_t(px8 - look.img->rgba.data()) / 4;
    if (look.glow && ti < skin.glow.size() && skin.glow[ti] != 0) {
      std::copy_n(base, 3, out);
      return;
    }
    // The GPU's atlas keeps the shine halved: the same steps here.
    if (ti < skin.shine.size()) shine = float(skin.shine[ti] >> 1) * (1.0f / 127);
  }
  float diff[3], spec[3];
  shade_held(look.light, q.p, q.n, diff, spec);
  for (int k = 0; k < 3; ++k) out[k] = base[k] * diff[k] + spec[k] * shine;
}

}  // namespace

ViewTarget make_target(int width, int height, int supersample, const float background[3]) {
  ViewTarget t;
  t.supersample = supersample < 1 ? 1 : supersample > 4 ? 4 : supersample;
  t.width = width * t.supersample;
  t.height = height * t.supersample;
  const size_t n = size_t(t.width) * size_t(t.height);
  t.rgb.resize(n * 3);
  for (size_t i = 0; i < n; ++i)
    for (int k = 0; k < 3; ++k) t.rgb[i * 3 + k] = background[k];
  t.depth.assign(n, kInf);
  return t;
}

void clear_depth(ViewTarget& t) { t.depth.assign(t.depth.size(), kInf); }

void draw_lit(ViewTarget& t, const DrawLit& d, const Lighting& light) {
  const float tan_y = static_cast<float>(libm::tan(d.fov_y * 0.5));
  const float tan_x = tan_y * float(t.width) / float(t.height);
  const float hw = 0.5f * float(t.width), hh = 0.5f * float(t.height);
  const Look look = look_of(d, light);
  const float near_m = static_cast<float>(d.near_m);

  for (size_t tri = 0; tri + 2 < d.indices.size(); tri += 3) {
    if (tri / 3 < d.hidden.size() && d.hidden[tri / 3] != 0) continue;
    Vert v[3];
    for (int c = 0; c < 3; ++c) v[c] = corner(look, d.indices[tri + c]);
    const Edges edges = edges_of(v);
    if (d.cull_back && !faces_eye(edges, v[0].p)) continue;
    Vert poly[4];
    const int pn = clip_near(v, near_m, poly);
    if (pn < 3) continue;
    Screen s[4];
    for (int i = 0; i < pn; ++i) {
      const float iz = 1.0f / poly[i].p[2];
      const float x = d.mirror ? -poly[i].p[0] : poly[i].p[0];
      s[i] = {(x * iz / tan_x + 1) * hw, (1 - poly[i].p[1] * iz / tan_y) * hh, iz};
    }
    for (int f = 1; f + 1 < pn; ++f) {
      const int id[3] = {0, f, f + 1};
      const Screen& a = s[id[0]];
      const Screen& b = s[id[1]];
      const Screen& c = s[id[2]];
      const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
      if (area == 0) continue;
      const float inv_area = 1.0f / area;
      int x0 = int(std::floor(std::fmin(a.x, std::fmin(b.x, c.x))));
      int x1 = int(std::ceil(std::fmax(a.x, std::fmax(b.x, c.x))));
      int y0 = int(std::floor(std::fmin(a.y, std::fmin(b.y, c.y))));
      int y1 = int(std::ceil(std::fmax(a.y, std::fmax(b.y, c.y))));
      x0 = x0 < 0 ? 0 : x0;
      y0 = y0 < 0 ? 0 : y0;
      x1 = x1 > t.width ? t.width : x1;
      y1 = y1 > t.height ? t.height : y1;
      for (int y = y0; y < y1; ++y) {
        const float py = float(y) + 0.5f;
        for (int x = x0; x < x1; ++x) {
          const float px = float(x) + 0.5f;
          float w0 = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) * inv_area;
          float w1 = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) * inv_area;
          float w2 = 1 - w0 - w1;
          if (w0 < 0 || w1 < 0 || w2 < 0) continue;
          const float iz = w0 * a.inv_z + w1 * b.inv_z + w2 * c.inv_z;
          const float z = 1.0f / iz;
          const size_t at = size_t(y) * size_t(t.width) + size_t(x);
          if (z >= t.depth[at]) continue;
          t.depth[at] = z;
          // Perspective-correct weights.
          w0 *= a.inv_z * z;
          w1 *= b.inv_z * z;
          w2 *= c.inv_z * z;
          Vert q;
          const Vert& va = poly[id[0]];
          const Vert& vb = poly[id[1]];
          const Vert& vc = poly[id[2]];
          for (int k = 0; k < 3; ++k) {
            q.p[k] = va.p[k] * w0 + vb.p[k] * w1 + vc.p[k] * w2;
            q.n[k] = va.n[k] * w0 + vb.n[k] * w1 + vc.n[k] * w2;
            q.a[k] = va.a[k] * w0 + vb.a[k] * w1 + vc.a[k] * w2;
          }
          const float len = std::sqrt(q.n[0] * q.n[0] + q.n[1] * q.n[1] + q.n[2] * q.n[2]);
          if (len > 0)
            for (int k = 0; k < 3; ++k) q.n[k] /= len;
          shade_point(look, q, edges, &t.rgb[at * 3]);
        }
      }
    }
  }
}

std::vector<uint8_t> resolve(const ViewTarget& t, double exposure) {
  const int ss = t.supersample;
  const int w = t.width / ss, h = t.height / ss;
  const auto& table = srgb_table();
  std::vector<uint8_t> out(size_t(w) * size_t(h) * 4);
  const float scale = static_cast<float>(exposure) / float(ss * ss);
  constexpr float kKnee = 0.8f;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      float sum[3] = {0, 0, 0};
      for (int j = 0; j < ss; ++j)
        for (int i = 0; i < ss; ++i) {
          const size_t at = (size_t(y * ss + j) * size_t(t.width) + size_t(x * ss + i)) * 3;
          for (int k = 0; k < 3; ++k) sum[k] += t.rgb[at + k];
        }
      uint8_t* o = &out[(size_t(y) * size_t(w) + size_t(x)) * 4];
      for (int k = 0; k < 3; ++k) {
        float v = sum[k] * scale;
        if (v > kKnee) {
          const float e = v - kKnee;
          v = kKnee + e / (1 + e / (1 - kKnee));
        }
        v = v < 0 ? 0 : v > 1 ? 1 : v;
        o[k] = table[size_t(std::lround(v * kSteps))];
      }
      o[3] = 255;
    }
  }
  return out;
}

std::vector<uint8_t> resolve_over(const ViewTarget& t, std::span<const uint8_t> under,
                                  double exposure) {
  const int ss = t.supersample;
  const int w = t.width / ss, h = t.height / ss;
  const auto& table = srgb_table();
  std::vector<uint8_t> out(under.begin(), under.end());
  out.resize(size_t(w) * size_t(h) * 4, 255);
  constexpr float kKnee = 0.8f;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      float sum[3] = {0, 0, 0};
      int covered = 0;
      for (int j = 0; j < ss; ++j)
        for (int i = 0; i < ss; ++i) {
          const size_t at = size_t(y * ss + j) * size_t(t.width) + size_t(x * ss + i);
          if (!(t.depth[at] < std::numeric_limits<float>::infinity())) continue;
          ++covered;
          for (int k = 0; k < 3; ++k) sum[k] += t.rgb[at * 3 + k];
        }
      if (covered == 0) continue;
      const float c = float(covered) / float(ss * ss);
      uint8_t* o = &out[(size_t(y) * size_t(w) + size_t(x)) * 4];
      for (int k = 0; k < 3; ++k) {
        float v = sum[k] * static_cast<float>(exposure) / float(covered);
        if (v > kKnee) {
          const float e = v - kKnee;
          v = kKnee + e / (1 + e / (1 - kKnee));
        }
        v = c * v + (1 - c) * assets::srgb_to_linear(o[k]);
        v = v < 0 ? 0 : v > 1 ? 1 : v;
        o[k] = table[size_t(std::lround(v * kSteps))];
      }
      o[3] = 255;
    }
  }
  return out;
}

void place_held(const HeldModel& model, const Placement& place, int a, int b, double t,
                std::vector<float>& out_positions, std::vector<float>& out_normals) {
  std::vector<float> p, n;
  pose_frames(model, a, b, t, p, n);
  out_positions.resize(p.size());
  out_normals.resize(n.size());
  for (size_t i = 0; i + 2 < p.size(); i += 3) {
    place_point(place, &p[i], &out_positions[i]);
    place_vector(place, &n[i], &out_normals[i]);
    if (i / 3 >= model.anchor.size()) continue;
    for (size_t k = 0; k < 3; ++k)
      out_positions[i + k] -= static_cast<float>(place.moved_m[k]) * model.anchor[i / 3];
  }
}

double held_coverage(const HeldModel& model, const Placement& place, double fov_y, int width,
                     int height) {
  std::vector<float> p, n;
  place_held(model, place, 0, 0, 0, p, n);
  const float black[3] = {0, 0, 0};
  ViewTarget t = make_target(width, height, 1, black);
  DrawLit d;
  d.positions = p;
  d.normals = n;
  d.indices = model.indices;
  d.colour = model.colour;
  d.uv = model.uv;
  d.skin = model.skin.image.rgba.empty() ? nullptr : &model.skin;
  d.fov_y = place.fov_y > 0 ? place.fov_y : fov_y;
  d.near_m = 0.01;
  d.cull_back = false;
  draw_lit(t, d, Lighting{});
  size_t covered = 0;
  for (float z : t.depth)
    if (z < 1e30f) ++covered;
  return t.depth.empty() ? 0.0 : static_cast<double>(covered) / static_cast<double>(t.depth.size());
}

}  // namespace ge::viewmodel
