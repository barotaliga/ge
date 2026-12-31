// The map's fires: each fire's light entity to a flame at its model's flame, its level its light's;
// a large flame as a bonfire, its tongues, its air and its sparks; a caged one as a lantern.
//
// ge:summary The map's fires as flames: the preset by kind, the base, the light's level, bonfires
// ge:keywords brush bsp torch flame fire bsp_fires bonfire sparks place_fires fire_air lantern
// ge:keywords bend_fires fire_lean passing-wind
// ge:skill bsp render
// ge:test tests/bsp_bsp_flames_test.cpp
#include "bsp/app/bsp_flames.hpp"

#include <algorithm>
#include <cmath>

#include "bsp/survey.hpp"
#include "render/emitters.hpp"

namespace ge::bsp::app {

namespace {

// Where the middle of a fire's light is, a share of its gas's height over its foot.
constexpr double kGasMiddle = 0.35;

// The base of a light's fire, engine m.
void base_of(const PointLight& l, double out[3]) {
  if (l.fire_placed) {
    for (int k = 0; k < 3; ++k) out[k] = l.fire_at[k];
    return;
  }
  out[0] = l.pos[0];
  out[1] = l.pos[1] + (l.fire == Fire::wall_torch ? kTorchBase : kLargeBase) * kUnitM;
  out[2] = l.pos[2];
}

// A seed's phase in 0..2 pi, its `salt`th.
double phase(uint32_t seed, uint32_t salt) {
  uint32_t h = (seed ^ (salt * 0x9e3779b9u)) * 0x85ebca6bu;
  h ^= h >> 13;
  h *= 0xc2b2ae35u;
  h ^= h >> 16;
  return h / 4294967296.0 * 6.283185307179586;
}

// What straight up from `p` (engine m) meets within `reach` m: the sky (2), a wall (1) or neither
// (0).
int up_from(const Map& map, double x, double y, double z, double reach) {
  const float f[3] = {float(x / kUnitM), float(z / kUnitM), float(y / kUnitM)};
  const Cell here = leaf_cell(map, map.leaves[leaf_at(map, f)]);
  if (here == Cell::sky) return 2;
  if (here == Cell::solid) return 1;
  const double from[3] = {x / kUnitM, z / kUnitM, y / kUnitM}, up[3] = {0, 0, 1};
  const Cell c = march(map, from, up, reach / kUnitM, 0.25 / kUnitM);
  return c == Cell::sky ? 2 : c == Cell::solid ? 1 : 0;
}

}  // namespace

bool is_bonfire(const PointLight& l, const FireLook& look) {
  return look.bonfires && l.fire == Fire::large;
}

double fire_height(const PointLight& l, bool bonfires) {
  if (l.fire_box[1] > 0 && l.fire != Fire::none && !(bonfires && l.fire == Fire::large))
    return kFaceFireTall * l.fire_box[1];
  switch (l.fire) {
    case Fire::none:
      return 0;
    case Fire::wall_torch:
      return kTorchHeight;
    case Fire::large:
      return bonfires ? kBonfireHeight : kLargeHeight;
    case Fire::lantern:
      return bonfires ? kLanternHeight : kLargeHeight;
    case Fire::flame:
      break;
  }
  return kLargeHeight;
}

double fire_light_lift(const PointLight& l, bool bonfires) {
  if (l.fire == Fire::none) return 0;
  const double base = l.fire == Fire::wall_torch ? kTorchBase : kLargeBase;
  return (base + kGasMiddle * fire_height(l, bonfires)) * kUnitM;
}

double fire_light_size(const PointLight& l, bool bonfires) {
  return fire_height(l, bonfires) * kUnitM;
}

double fire_light_gain(const PointLight& l, bool bonfires) {
  if (!bonfires) return 1;
  return l.fire == Fire::large ? kBonfireLight : l.fire == Fire::lantern ? kLanternLight : 1.0;
}

void place_fires(Scene& scene) {
  if (scene.map.leaves.empty() || scene.map.nodes.empty()) return;
  // The flame's middle and four columns round it, at the reach of a bonfire's tongues and past.
  constexpr double kRound[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (PointLight& l : scene.lights) {
    if (l.fire == Fire::none) continue;
    double b[3];
    base_of(l, b);
    int open = 0;
    bool room = true;
    for (const auto& r : kRound) {
      const double x = b[0] + r[0] * kBonfireReach, z = b[2] + r[1] * kBonfireReach;
      if (up_from(scene.map, x, b[1] + 0.3, z, kBonfireRoom) == 1) room = false;
      open += up_from(scene.map, x, b[1] + 0.3, z, 200) == 2;
    }
    l.sky = static_cast<float>(open / 5.0);
    if (l.fire == Fire::large && !room) l.fire = Fire::lantern;
  }
}

void fire_air(const PointLight& l, const FireLook& look, double t, double out[3]) {
  const double open = l.sky;
  const double a = phase(l.seed, 1), b = phase(l.seed, 2);
  // Two slow swings, a few seconds each, so no two fires sway together.
  out[0] = look.air[0] * open + look.draught * std::sin(0.61 * t + a);
  out[1] = look.air[1] * open;
  out[2] = look.air[2] * open + look.draught * std::sin(0.47 * t + b);
}

namespace {

// Light `l`'s flame (its main body, `k` 0, or a bonfire's lesser tongue `k`) at `base`, puffing at
// its width's rate times the pace, its light's level unset.
render::Flame fire_flame(const PointLight& l, const FireLook& look, const double base[3], int k) {
  const auto pace = static_cast<float>(std::max(look.pace, 0.0));
  const auto puffs = [&](render::Flame f) {
    f.puff_hz = render::flame_puff_hz(2.0f * f.radius_m) * pace;
    return f;
  };
  if (!is_bonfire(l, look)) {
    render::Flame f = l.fire == Fire::wall_torch ? render::torch_flame(base, l.seed)
                                                 : render::brazier_flame(base, l.seed);
    const double tall = fire_height(l, look.bonfires);
    const double h = tall * kUnitM;
    // A lantern's flame grows fatter than it grows tall: it fills its cage.
    const double fat = tall > kLargeHeight ? kLanternWidth * kLargeHeight / tall : 1.0;
    f.radius_m = static_cast<float>(f.radius_m * h / f.height_m * fat);
    f.height_m = static_cast<float>(h);
    if (l.fire_box[0] > 0) {  // a long wall of flame faces: one fire no wider than it is tall
      const int wide = std::min(l.fire_box[0], l.fire_box[1]);
      f.radius_m = static_cast<float>(kFaceFireRadius * wide * kUnitM);
    }
    return puffs(f);
  }
  // The heap's main body, and four lesser tongues round its bed, turned by the seed: a heap
  // burns in several flames, never one.
  constexpr double kTongue[5] = {1.0, 0.62, 0.5, 0.7, 0.45};  // each one's height, a share
  double at[3] = {base[0], base[1], base[2]};
  if (k > 0) {
    const double a = phase(l.seed, 3) + 1.5707963267948966 * k;
    at[0] += kBonfireBed * std::cos(a);
    at[2] += kBonfireBed * std::sin(a);
  }
  render::Flame f = render::bonfire_flame(at, l.seed * 5u + uint32_t(k));
  f.radius_m = static_cast<float>(f.radius_m * (k == 0 ? 1.3 : 0.75 * kTongue[k]));
  f.height_m = static_cast<float>(kTongue[k] * kBonfireHeight * kUnitM);
  return puffs(f);
}

}  // namespace

double fire_flicker(const PointLight& l, double t_s, const FireLook& look) {
  if (l.fire == Fire::none) return flicker_at(l, t_s);
  double base[3];
  base_of(l, base);
  return kFireFlickerMean * render::flame_puff_level(fire_flame(l, look, base, 0), t_s);
}

void fire_sway(const PointLight& l, double t_s, const FireLook& look, float out[3]) {
  out[0] = out[1] = out[2] = 0;
  if (l.fire == Fire::none) return;
  constexpr double kTurn = 6.283185307179586;
  // Two swings an axis, turns a second, none a multiple of another: it never seems to repeat.
  constexpr double kSlow[3] = {0.71, 0.93, 0.59}, kQuick[3] = {1.87, 2.41, 2.13};
  const double t = t_s * std::max(look.pace, 0.0) * kTurn;
  const double wide = kFireSway * fire_height(l, look.bonfires) * kUnitM;
  for (uint32_t k = 0; k < 3; ++k) {
    const double swing = 0.65 * std::sin(kSlow[k] * t + phase(l.seed, 4 + k)) +
                         0.35 * std::sin(kQuick[k] * t + phase(l.seed, 7 + k));
    out[k] = static_cast<float>(swing * wide * (k == 1 ? 0.5 : 1.0));
  }
}

void fire_middle(const PointLight& l, bool bonfires, double out[3]) {
  base_of(l, out);
  out[1] += kGasMiddle * fire_height(l, bonfires) * kUnitM;
}

bool bend_fires(const Scene& scene, const FireLook& look, FireAirFn air, const void* ctx,
                double dt_s, std::vector<render::FlameBend>& bends) {
  // Leaning less than this (m/s of wind, and of its change a second), a flame stands.
  constexpr float kStands = 0.004f;
  bool leans = false;
  bends.resize(scene.lights.size());
  for (size_t i = 0; i < bends.size(); ++i) {
    const PointLight& l = scene.lights[i];
    if (l.fire == Fire::none) continue;
    double at[3], moves[3] = {0, 0, 0};
    fire_middle(l, look.bonfires, at);
    air(ctx, at, moves);
    render::FlameBend& b = bends[i];
    const bool still = moves[0] == 0 && moves[2] == 0;
    if (still && b.wind[0] == 0 && b.wind[1] == 0 && b.rate[0] == 0 && b.rate[1] == 0) continue;
    render::Flame f = fire_flame(l, look, at, 0);
    render::bend_flame(f, b, moves, dt_s);
    if (still && std::fabs(b.wind[0]) < kStands && std::fabs(b.wind[1]) < kStands &&
        std::fabs(b.rate[0]) < 10 * kStands && std::fabs(b.rate[1]) < 10 * kStands)
      b = {};
    else
      leans = true;
  }
  if (!leans) bends.clear();
  return leans;
}

void fire_lean(const PointLight& l, const FireLook& look, const render::FlameBend& bend,
               float out[3]) {
  out[0] = out[1] = out[2] = 0;
  if (l.fire == Fire::none) return;
  const double base[3] = {0, 0, 0};
  // The gas's axis bows: its lean at a height goes as the square of it (flame.wgsl's flame_lean).
  const double up = kGasMiddle * kGasMiddle * fire_height(l, look.bonfires) * kUnitM;
  const double rise = std::max(fire_flame(l, look, base, 0).rise_mps, 0.1f);
  for (size_t k = 0; k < 2; ++k)
    out[2 * k] = static_cast<float>(std::clamp(bend.wind[k] / rise, -1.5, 1.5) * up);
}

void fire_stand(const PointLight& l, const double lamp[3], bool bonfires, float out[3]) {
  out[0] = out[1] = out[2] = 0;
  if (l.fire == Fire::none) return;
  double at[3], d2 = 0;
  fire_middle(l, bonfires, at);
  for (size_t k = 0; k < 3; ++k) d2 += (at[k] - lamp[k]) * (at[k] - lamp[k]);
  if (d2 > kFireStandM * kFireStandM) return;
  for (size_t k = 0; k < 3; ++k) out[k] = static_cast<float>(at[k] - lamp[k]);
}

std::vector<int32_t> lamp_fires(std::span<const bake::Light> lamps,
                                std::span<const PointLight> lights) {
  std::vector<int32_t> out(lamps.size(), -1);
  for (size_t i = 0; i < lamps.size(); ++i) {
    const bake::Light& lamp = lamps[i];
    if (lamp.kind == bake::LightKind::sun) continue;
    double best = kFireLampM * kFireLampM;
    for (size_t j = 0; j < lights.size(); ++j) {
      const PointLight& l = lights[j];
      if (l.fire == Fire::none) continue;
      double gas[3];
      fire_middle(l, false, gas);
      double at_light = 0, at_gas = 0;
      for (int k = 0; k < 3; ++k) {
        at_light += (lamp.pos[k] - l.pos[k]) * (lamp.pos[k] - l.pos[k]);
        at_gas += (lamp.pos[k] - gas[k]) * (lamp.pos[k] - gas[k]);
      }
      const double off = std::min(at_light, at_gas);
      if (off >= best) continue;
      best = off;
      out[i] = static_cast<int32_t>(j);
    }
  }
  return out;
}

void bsp_fires(const Scene& scene, double t_s, double brightness, std::vector<render::Flame>& out,
               const FireLook& look) {
  out.clear();
  const auto pace = static_cast<float>(std::max(look.pace, 0.0));
  const auto relative = static_cast<float>(kFireGlow * brightness);
  for (size_t i = 0; i < scene.lights.size(); ++i) {
    const PointLight& l = scene.lights[i];
    if (l.fire == Fire::none) continue;
    double base[3];
    base_of(l, base);
    const render::FlameBend bend = i < look.bends.size() ? look.bends[i] : render::FlameBend{};
    // The gas and the light it casts swell and dim with the main body's puffs as one.
    const double level = render::flame_puff_level(fire_flame(l, look, base, 0), t_s);
    if (!is_bonfire(l, look)) {
      render::Flame f = fire_flame(l, look, base, 0);
      f.level = static_cast<float>(level);
      f.relative = relative;
      f.wind[0] = bend.wind[0];
      f.wind[2] = bend.wind[1];
      out.push_back(f);
      continue;
    }
    double air[3];
    fire_air(l, look, t_s, air);
    air[0] += double{bend.wind[0]};
    air[2] += double{bend.wind[1]};
    for (int k = 0; k < 5; ++k) {
      render::Flame f = fire_flame(l, look, base, k);
      // Each tongue puffs on its own (its own seed), its body's glow the heap's light.
      for (int a = 0; a < 3; ++a) f.wind[a] = static_cast<float>(air[a]) * pace;
      f.rise_mps *= pace;
      f.level = k == 0 ? static_cast<float>(level) : render::flame_puff_level(f, t_s);
      f.relative = relative;
      out.push_back(f);
    }
  }
}

void bonfire_sparks(const Scene& scene, double t0_s, double t1_s, const FireLook& look,
                    std::vector<render::Particle>& out) {
  if (!look.bonfires) return;
  for (size_t i = 0; i < scene.lights.size(); ++i) {
    const PointLight& l = scene.lights[i];
    if (!is_bonfire(l, look)) continue;
    render::AreaEmitter e;
    e.kind = render::AreaEmitter::Kind::sparks;
    base_of(l, e.centre);
    e.half[0] = e.half[2] = 0.3;
    e.half[1] = 0.25;
    e.centre[1] += e.half[1];
    e.rate = kBonfireSparks;
    e.seed = l.seed * 7u + 1u;
    fire_air(l, look, t1_s, e.air);
    render::emit_area(e, t0_s, t1_s, out);
  }
}

}  // namespace ge::bsp::app
