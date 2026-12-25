// The nearest face is found by asking every triangle: some hundred lamps, once a map.
//
// ge:summary Defines find_fixtures: the way from each lamp to the nearest triangle, hues shared
// ge:keywords relight find_fixtures lamp radius nearest-face point-triangle distance
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/fixture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ge::relight {

namespace {

constexpr double kOnePlace = 0.3;  // m: lamps nearer than this are one flame

double lum(const float* c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }
// How far a colour is from grey, 0..1.
double tint(const double* c) {
  const double most = std::max({c[0], c[1], c[2]});
  return most > 0 ? 1 - std::min({c[0], c[1], c[2]}) / most : 0;
}

using V3 = std::array<double, 3>;

V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// The square of the way from `p` to the edge from `a` to `b`.
double edge2(const V3& p, const V3& a, const V3& b) {
  const V3 ab = sub(b, a), ap = sub(p, a);
  const double t = std::clamp(dot(ap, ab) / std::max(dot(ab, ab), 1e-12), 0.0, 1.0);
  const V3 d = {ap[0] - ab[0] * t, ap[1] - ab[1] * t, ap[2] - ab[2] * t};
  return dot(d, d);
}

double triangle2(const V3& p, const std::array<V3, 3>& v) {
  const V3 n = cross(sub(v[1], v[0]), sub(v[2], v[0]));
  const double nn = dot(n, n);
  bool over = nn > 0;
  for (size_t k = 0; k < 3; k++)
    over = over && dot(cross(sub(v[(k + 1) % 3], v[k]), sub(p, v[k])), n) >= 0;
  if (over) {
    const double off = dot(sub(p, v[0]), n);
    return off * off / nn;
  }
  return std::min({edge2(p, v[0], v[1]), edge2(p, v[1], v[2]), edge2(p, v[2], v[0])});
}

}  // namespace

void fit_lamp(const Fixture& f, bake::Light& l) {
  l.radius = double{f.radius};
  for (size_t k = 0; k < 3; k++) l.colour[k] = double{f.colour[k]};
}

std::vector<Fixture> find_fixtures(const bake::Scene& scene) {
  std::vector<Fixture> out(scene.lights.size());
  for (size_t i = 0; i < out.size(); i++) {
    const bake::Light& l = scene.lights[i];
    Fixture& f = out[i];
    f.radius = static_cast<float>(l.radius);
    for (size_t k = 0; k < 3; k++) f.colour[k] = static_cast<float>(l.colour[k]);
    if (l.kind == bake::LightKind::sun) continue;
    const V3 p = {l.pos[0], l.pos[1], l.pos[2]};
    const bake::Light* most = &l;
    for (const bake::Light& o : scene.lights) {
      const V3 d = sub({o.pos[0], o.pos[1], o.pos[2]}, p);
      if (o.kind != bake::LightKind::sun && dot(d, d) < kOnePlace * kOnePlace &&
          tint(o.colour) > tint(most->colour))
        most = &o;
    }
    if (most != &l) {
      float hue[3];
      for (size_t k = 0; k < 3; k++) hue[k] = static_cast<float>(most->colour[k]);
      const double level = lum(f.colour) / std::max(lum(hue), 1e-9);
      for (size_t k = 0; k < 3; k++) f.colour[k] = static_cast<float>(hue[k] * level);
    }
    if (l.kind != bake::LightKind::point || l.core <= l.radius) continue;
    double near2 = l.core * l.core;
    for (size_t t = 0; t < scene.triangles(); t++) {
      std::array<V3, 3> v;
      for (size_t c = 0; c < 3; c++)
        for (size_t k = 0; k < 3; k++)
          v[c][k] = double{scene.positions[size_t{scene.indices[t * 3 + c]} * 3 + k]};
      near2 = std::min(near2, triangle2(p, v));
    }
    f.radius = static_cast<float>(std::max(l.radius, std::sqrt(near2)));
  }
  return out;
}

}  // namespace ge::relight
