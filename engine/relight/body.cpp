// A figure's light: shadow rays from three heights to each lamp that could matter, a round of rays
// for the rest, each reading the wall it meets.
//
// ge:summary Defines light_body (lamps by shadow rays, the room by a round of rays) and carry_body
// ge:keywords relight light_body carry_body shadow-ray fibonacci-sphere ambient-cube gain
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/body.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"
#include "relight/lattice.hpp"

namespace ge::relight {

namespace {

struct Reach {
  uint16_t lamp;
  double worth;
};

double most(const double c[3]) { return std::max(c[0], std::max(c[1], c[2])); }

// Whether the way from `p` to the lamp is clear of the world (a window of sky blocks nothing).
bool clear(const bake::Scene& scene, const bake::Bvh& tree, const double p[3],
           const bake::Light& l) {
  bake::Ray ray;
  const bool sun = l.kind == bake::LightKind::sun;
  for (int k = 0; k < 3; k++) {
    ray.o[k] = static_cast<float>(p[k]);
    ray.d[k] = static_cast<float>(sun ? -l.dir[k] : l.pos[k] - p[k]);
  }
  ray.t_min = 0;
  ray.t_max = sun ? 1e6f : 0.98f;
  const bake::Hit hit = bake::closest_hit(tree, ray);
  return !hit.hit() || scene.materials[scene.tri_material[hit.tri]].sky;
}

// The gain the map's mood has where a ray down from `p` lands (1: nothing under it).
double gain_under(const Field& field, const bake::Bvh& tree, const double p[3]) {
  bake::Ray ray;
  for (int k = 0; k < 3; k++) ray.o[k] = static_cast<float>(p[k]);
  ray.d[0] = ray.d[2] = 0;
  ray.d[1] = -1;
  ray.t_max = 64;
  const bake::Hit hit = bake::closest_hit(tree, ray);
  if (!hit.hit() || field.tri_sheet[hit.tri] == kNone) return 1;
  const double at[3] = {p[0], p[1] - double{hit.t}, p[2]};
  double on[2];
  const uint32_t t = tile_under(field, field.tri_sheet[hit.tri], at, on);
  if (t == kNone) return 1;
  const float* g = field.tiles[t].gain;
  const double x = on[0] / kCells, y = on[1] / kCells;
  return (g[0] * (1 - x) + g[1] * x) * (1 - y) + (g[2] * (1 - x) + g[3] * x) * y;
}

}  // namespace

BodyLight light_body(const Field& field, const bake::Scene& scene, const bake::Bvh& tree,
                     const double centre[3], double half, std::span<const float> levels,
                     std::span<const bake::Light> guests, const BodySpec& spec) {
  BodyLight out;
  const auto still = static_cast<uint32_t>(scene.lights.size());
  std::array<Reach, 24> near{};
  size_t count = 0;
  for (uint32_t i = 0; i < still + guests.size(); i++) {
    const bake::Light l = i < still ? field_lamp(field, scene.lights, i) : guests[i - still];
    double d2 = 0;
    for (int k = 0; k < 3; k++) d2 += (l.pos[k] - centre[k]) * (l.pos[k] - centre[k]);
    const double level = i < still && i < levels.size() ? levels[i] : 1.0;
    const double fall = l.kind == bake::LightKind::sun ? 1.0 : lamp_fall(l, std::sqrt(d2));
    const double worth = most(l.colour) * level * fall;
    if (worth < spec.faint) continue;
    // Kept in order, the strongest first.
    size_t at = count < near.size() ? count++ : near.size();
    if (at == near.size()) {
      if (near[at - 1].worth >= worth) continue;
      at--;
    }
    for (; at > 0 && near[at - 1].worth < worth; at--) near[at] = near[at - 1];
    near[at] = {static_cast<uint16_t>(i), worth};
  }
  const double gain = gain_under(field, tree, centre);
  out.middle = static_cast<float>(centre[1]);
  out.half = static_cast<float>(half);
  out.gain = static_cast<float>(gain);
  int named = 0;
  for (size_t i = 0; i < count; i++) {
    const bake::Light l = near[i].lamp < still ? field_lamp(field, scene.lights, near[i].lamp)
                                               : guests[near[i].lamp - still];
    int seen = 0;
    float shares[3] = {0, 0, 0};
    for (int h = -1; h <= 1; h++) {
      const double p[3] = {centre[0], centre[1] + half * 0.7 * h, centre[2]};
      if (!clear(scene, tree, p, l)) continue;
      shares[h + 1] = 1;
      seen++;
    }
    if (seen == 0) continue;
    const bool guest = near[i].lamp >= still;
    const double share = seen / 3.0 * (guest ? 1.0 : gain);
    if (named < kBodyLamps) {
      out.lamp[named] = near[i].lamp;
      std::copy(std::begin(shares), std::end(shares), out.seen[named++]);
      continue;
    }
    double to[3], dist = 0;
    for (int k = 0; k < 3; k++) {
      to[k] = l.kind == bake::LightKind::sun ? -l.dir[k] : l.pos[k] - centre[k];
      dist += to[k] * to[k];
    }
    dist = std::sqrt(std::max(dist, 1e-9));
    const double e = near[i].worth / std::max(most(l.colour), 1e-9) * share;
    for (int f = 0; f < 6; f++) {
      const double facing = lamp_turn(l, to[f / 2] * ((f & 1) != 0 ? -1 : 1), dist);
      if (facing <= 0) continue;
      for (int k = 0; k < 3; k++) out.cube[f][k] += static_cast<float>(l.colour[k] * e * facing);
    }
  }
  const double each = 4.0 / std::max(spec.rays, 1);
  for (int r = 0; r < spec.rays; r++) {
    const double y = 1 - (2.0 * r + 1) / spec.rays, ring = std::sqrt(1 - y * y),
                 a = r * 2.399963229728653;
    const double way[3] = {ring * core::libm::cos(a), y, ring * core::libm::sin(a)};
    bake::Ray ray;
    for (int k = 0; k < 3; k++) {
      ray.o[k] = static_cast<float>(centre[k]);
      ray.d[k] = static_cast<float>(way[k]);
    }
    ray.t_min = 0;
    const bake::Hit hit = bake::closest_hit(tree, ray);
    float shown[3] = {0, 0, 0};
    if (hit.hit()) {
      const bake::Material& m = scene.materials[scene.tri_material[hit.tri]];
      double p[3];
      for (int k = 0; k < 3; k++) p[k] = centre[k] + way[k] * double{hit.t};
      if (m.sky) {
        for (size_t k = 0; k < 3; k++)
          shown[k] =
              field.learnt.lamps.empty() ? scene.sky[k] : static_cast<float>(field.learnt.sky[k]);
      } else if (field.tri_sheet[hit.tri] != kNone) {
        float e[3];
        double on[2];
        field_light(field, scene, hit.tri, p, levels.empty() ? nullptr : levels.data(), e);
        const uint32_t t = tile_under(field, field.tri_sheet[hit.tri], p, on);
        if (t != kNone)
          for (int k = 0; k < 3; k++) shown[k] = e[k] * field.tiles[t].albedo[k];
      }
      for (int k = 0; k < 3; k++) shown[k] += m.emit[k];
    }
    for (int f = 0; f < 6; f++) {
      const double facing = way[f / 2] * ((f & 1) != 0 ? -1 : 1);
      if (facing <= 0) continue;
      for (int k = 0; k < 3; k++) out.cube[f][k] += static_cast<float>(shown[k] * facing * each);
    }
  }
  return out;
}

void carry_body(BodyLight& shown, const BodyLight& now, float share) {
  share = std::clamp(share, 0.0f, 1.0f);
  bool met[kBodyLamps] = {false, false, false, false};
  for (int s = 0; s < kBodyLamps; s++) {
    if (shown.lamp[s] == kNoLamp) continue;
    const float* to = nullptr;
    for (int n = 0; n < kBodyLamps; n++) {
      if (now.lamp[n] != shown.lamp[s]) continue;
      met[n] = true;
      to = now.seen[n];
    }
    float left = 0;
    for (int h = 0; h < 3; h++) {
      shown.seen[s][h] += ((to != nullptr ? to[h] : 0.0f) - shown.seen[s][h]) * share;
      left = std::max(left, shown.seen[s][h]);
    }
    if (to == nullptr && left < 0.02f) shown.lamp[s] = kNoLamp;
  }
  for (int n = 0; n < kBodyLamps; n++) {
    if (met[n] || now.lamp[n] == kNoLamp) continue;
    int at = -1;
    for (int s = 0; s < kBodyLamps && at < 0; s++)
      if (shown.lamp[s] == kNoLamp) at = s;
    if (at < 0) continue;  // room comes as an old one fades
    shown.lamp[at] = now.lamp[n];
    for (int h = 0; h < 3; h++) shown.seen[at][h] = now.seen[n][h] * share;
  }
  shown.middle = now.middle;
  shown.half = now.half;
  shown.gain += (now.gain - shown.gain) * share;
  for (int f = 0; f < 6; f++)
    for (int k = 0; k < 3; k++) shown.cube[f][k] += (now.cube[f][k] - shown.cube[f][k]) * share;
}

}  // namespace ge::relight
