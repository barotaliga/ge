// Shooter's Edge's enhanced beams (weapon_fx.hpp): the laser, the rail and its coil and spiral,
// the plasma's streak, their lights, the ion trail and the blaster's hit.
//
// ge:summary Shooter's Edge's enhanced beams: laser, rail, coil, spiral, plasma, blaster hit
// ge:keywords weapon-fx beam laser rail rail-coil rail-spiral plasma ion-trail blaster-hit
// ge:keywords rail-lights
// ge:skill render shooter
// ge:test tests/shooters_edge_weapon_fx_test.cpp
#include "shooters_edge/app/weapon_fx.hpp"

#include <algorithm>
#include <cmath>

#include "core/prng.hpp"
#include "render/impact.hpp"
#include "shooters_edge/app/weapon_fx_internal.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using gr::Particle;

using namespace detail::weapon_fx;

gr::BeamLook laser_look(float width_m, const float rgb[3]) {
  gr::BeamLook a;
  a.step_m = 1.0f;
  a.wander = 0;  // straight
  a.pull = 1;
  a.filaments = 1;
  a.strike_hz = 0;
  a.core_m = width_m;
  a.glow_m = width_m * 1.5f;
  a.core_keys = 0.3f;  // seen through, as bright as a lit wall at the classic's 0.3
  a.glow_keys = 0.05f;
  for (int k = 0; k < 3; ++k) a.core_rgb[k] = a.glow_rgb[k] = a.light_rgb[k] = rgb[k];
  a.flash = 0;
  a.flicker = 0;
  a.shimmer = 0;
  a.attack_s = 0.01f;
  a.release_s = 0.01f;
  a.light_cd = 0;
  a.hit_cd = 0;
  a.root_cd = 0;
  a.ember_s = 0;
  return a;
}

gr::BeamLook q2_rail_trail_look(float width_m, float radius_m, const float rgb[3], float fade_s) {
  gr::BeamLook a = laser_look(width_m, rgb);
  a.core_keys = 1;  // as bright as a lit wall, seen through at its edge
  a.glow_keys = 0.1f;
  a.release_s = fade_s > 0.01f ? fade_s : 0.01f;
  if (radius_m > 0) {  // the spiral: one thin line circling the core
    a.step_m = 0.06f;
    a.braid_m = radius_m;
    a.twist = 1.4f;  // a turn every 0.7 m
    a.core_m = 0.01f;
    a.glow_m = 0.03f;
  }
  return a;
}

void round_beam(gr::BeamLook& look) {
  look.glow_m = 0.01f;  // the least a sheath may be, unseen at no light
  look.glow_keys = 0;
  look.glow_cd = 0;
}

const gr::BeamLook& rail_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a;
    a.step_m = 0.25f;
    a.wander = 0;  // a straight line: the slug's path
    a.pull = 1;
    a.filaments = 1;
    a.braid_m = 0;
    a.twist = 0;
    a.spin_hz = 0;
    a.fork_chance = 0;
    a.strike_hz = 0;
    a.core_m = 0.03f;
    a.glow_m = 0.45f;
    a.core_rgb[0] = 0.72f, a.core_rgb[1] = 0.86f, a.core_rgb[2] = 1.0f;
    a.glow_rgb[0] = 0.2f, a.glow_rgb[1] = 0.42f, a.glow_rgb[2] = 1.0f;
    a.flash = 0.8f;
    a.flash_s = 0.05f;
    a.flicker = 0;
    a.shimmer = 0.15f;
    a.attack_s = 0.01f;
    a.release_s = float(kRailFadeS);
    a.light_cd = 1500;
    a.hit_cd = 900;
    a.root_cd = 300;
    a.light_rgb[0] = 0.4f, a.light_rgb[1] = 0.55f, a.light_rgb[2] = 1.0f;
    a.ember_s = 0.4f;
    return a;
  }();
  return l;
}

void rail_spiral(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-4) return;
  const double f[3] = {d[0] / len, d[1] / len, d[2] / len};
  // Two axes across the line for the spiral.
  double a[3] = {0, 1, 0};
  if (std::abs(f[1]) > 0.9) a[0] = 1, a[1] = 0;
  double u[3] = {f[1] * a[2] - f[2] * a[1], f[2] * a[0] - f[0] * a[2], f[0] * a[1] - f[1] * a[0]};
  const double ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  for (double& x : u) x /= ul;
  const double v[3] = {f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2],
                       f[0] * u[1] - f[1] * u[0]};
  static constexpr float kCore[3] = {0.9f, 0.95f, 1.0f};
  static constexpr float kCoil[3] = {0.25f, 0.45f, 1.0f};
  const int n = std::min(1500, int(len / 0.025));
  for (int i = 0; i < n; ++i) {
    const double s = len * i / n;
    const double ang = s * 2 * 3.14159265358979 / 0.6;  // a turn every 0.6 m
    const double c = std::cos(ang) * 0.07, sn = std::sin(ang) * 0.07;
    const double p[3] = {from[0] + f[0] * s + u[0] * c + v[0] * sn,
                         from[1] + f[1] * s + u[1] * c + v[1] * sn,
                         from[2] + f[2] * s + u[2] * c + v[2] * sn};
    Particle q = shine(p, kCoil, 2.0, 0.03, 0.9, r);
    for (int k = 0; k < 3; ++k) q.v[k] = float((u[k] * c + v[k] * sn) * 0.6);
    out->push_back(q);
    if (i % 3 == 0) {
      const double core[3] = {from[0] + f[0] * s, from[1] + f[1] * s, from[2] + f[2] * s};
      out->push_back(shine(core, kCore, 2.5, 0.02, 0.5, r));
    }
  }
}

const gr::BeamLook& plasma_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a;
    a.step_m = 0.04f;
    a.wander = 0;  // one straight hot streak, as the bolt is
    a.pull = 1;
    a.filaments = 1;
    a.braid_m = 0;
    a.twist = 0;
    a.spin_hz = 0;
    a.fork_chance = 0;
    a.strike_hz = 0;
    // A yellow core in an orange sheath, held to a few times the eye's white so the picture's
    // tone keeps them yellow and orange: seen end on as it flies away it is a yellow spark in an
    // orange glow, never a white ball.
    a.core_m = 0.03f;
    a.glow_m = 0.11f;
    a.core_keys = 1.1f;
    a.glow_keys = 0.45f;
    a.core_rgb[0] = 1.0f, a.core_rgb[1] = 0.68f, a.core_rgb[2] = 0.16f;
    a.glow_rgb[0] = 1.0f, a.glow_rgb[1] = 0.42f, a.glow_rgb[2] = 0.04f;
    a.flash = 0;
    a.flash_s = 0;
    a.flicker = 0.1f;
    a.shimmer = 0.15f;
    a.attack_s = 0.004f;
    a.release_s = float(kPlasmaFadeS);
    a.light_cd = 0;  // the shot's own light rides it (shot_glow)
    a.hit_cd = 0;
    a.root_cd = 0;
    a.ember_s = 0;
    return a;
  }();
  return l;
}

const gr::BeamLook& rail_coil_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a;
    a.step_m = 0.06f;  // a dozen steps a turn: a smooth line, never a polygon
    a.wander = 0;
    a.pull = 1;
    a.filaments = 1;
    a.braid_m = 0.075f;  // one line circling the beam
    a.twist = 1.4f;      // a turn every 0.7 m
    a.spin_hz = 0.35f;   // turning slowly as it fades
    a.fork_chance = 0;
    a.strike_hz = 0;
    a.core_m = 0.008f;
    a.glow_m = 0.08f;  // its faint glow
    a.core_cd = 4e3f;
    a.glow_cd = 40;
    a.core_rgb[0] = 0.62f, a.core_rgb[1] = 0.8f, a.core_rgb[2] = 1.0f;
    a.glow_rgb[0] = 0.18f, a.glow_rgb[1] = 0.38f, a.glow_rgb[2] = 1.0f;
    a.flash = 0.5f;
    a.flash_s = 0.05f;
    a.flicker = 0;
    a.shimmer = 0.1f;
    a.attack_s = 0.01f;
    a.release_s = float(kRailFadeS);
    a.light_cd = 0;  // the rail's lights are rail_lights'
    a.hit_cd = 0;
    a.root_cd = 0;
    a.ember_s = 0;
    return a;
  }();
  return l;
}

int rail_lights(const gr::BeamShot& shot, double t_s, Light* out) {
  const double d[3] = {shot.to[0] - shot.from[0], shot.to[1] - shot.from[1],
                       shot.to[2] - shot.from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  const double age = t_s - shot.born_s;
  if (len < 1e-4 || age < 0 || age > kRailFadeS) return 0;
  const double fade = (1 - age / kRailFadeS) * (1 - age / kRailFadeS);
  static constexpr float kRgb[3] = {0.4f, 0.55f, 1.0f};
  const int n = std::clamp(int(len / kRailLightEveryM), 1, kRailLights);
  for (int i = 0; i < n; ++i) {
    const double t = (i + 0.5) / n;
    const double at[3] = {shot.from[0] + d[0] * t, shot.from[1] + d[1] * t,
                          shot.from[2] + d[2] * t};
    out[i] = shot_glow(at, kRgb, kRailLightM, kRailLightLevel * fade, 0);
  }
  return n;
}

void ion_trail(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-4) return;
  const double f[3] = {d[0] / len, d[1] / len, d[2] / len};
  static constexpr float kVapour[3] = {0.8f, 0.88f, 1.0f};
  // The air the slug burnt through: a thin pale vapour along the line that rises and spreads.
  const int m = std::min(400, int(len / 0.12));
  for (int i = 0; i < m; ++i) {
    const double s = len * (i + rnd(r, 0, 1)) / m;
    const double p[3] = {from[0] + f[0] * s, from[1] + f[1] * s, from[2] + f[2] * s};
    Particle q = puff(p, rnd(r, 0.04, 0.08), rnd(r, 0.12, 0.3), 0.75, rnd(r, 0.08, 0.16),
                      rnd(r, 1.2, 2.2), kVapour, r);
    out->push_back(q);
  }
}

void plasma_sheds(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  static constexpr float kHot[3] = {1.0f, 0.78f, 0.22f};    // fresh off the bolt
  static constexpr float kEmber[3] = {1.0f, 0.36f, 0.05f};  // the most of them, cooler
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-4) return;
  // The classic's line of specks, one each kBoltSpeckM, as soft glowing beads that hang where
  // the bolt passed, drift a little and dim from yellow to a dull orange.
  const int n = std::min(64, std::max(1, int(len / kBoltSpeckM)));
  for (int i = 0; i < n; ++i) {
    const double t = (i + rnd(r, 0, 1)) / n;
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    const bool hot = rnd(r, 0, 1) < 0.25;
    Particle q =
        shine(p, hot ? kHot : kEmber, hot ? 1.5 : 1.0, hot ? 0.045 : 0.055, rnd(r, 0.3, 0.5), r);
    double v[3];
    unit(r, v);
    set_v(q, v, rnd(r, 0.15, 0.45));
    q.drag = 1.5f;
    q.fall = 0.08f;  // a slight sag as it fades
    q.glow = 1.0f;
    out->push_back(q);
  }
  // A small yellow glow round the bolt where it is now, gone by the next frame's: seen end on as
  // it flies away, a hot spark, never a ball.
  Particle head = shine(to, kHot, 1.4, 0.09, 0.03, r);
  for (float& v : head.v) v = 0;
  head.glow = 1.0f;
  out->push_back(head);
  // A faint orange haze along the line, the air it heated.
  if (rnd(r, 0, 1) < std::min(1.0, len / 0.3)) {
    const double t = rnd(r, 0, 1);
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    Particle h = shine(p, kEmber, 0.18, 0.1, rnd(r, 0.25, 0.4), r);
    h.grow = 0.25f;
    h.opacity = 0.5f;
    h.glow = 1.0f;
    out->push_back(h);
  }
}

void blaster_hit(const double p[3], uint32_t seed, Particles* out, bool green) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 24; ++i) {
    double d[3];
    unit(r, d);
    Particle q = green ? shine(p, kBfgRgb, 2.0, 0.03, rnd(r, 0.15, 0.4), r)
                       : ember(p, d, rnd(r, 1.5, 4.0), 2600, 0.12, rnd(r, 0.15, 0.4), r);
    if (green) set_v(q, d, rnd(r, 1.5, 4.0));
    q.size = float(rnd(r, 0.02, 0.035));
    out->push_back(q);
  }
  for (int i = 0; i < 6; ++i)
    out->push_back(shine(p, green ? kBfgRgb : kBoltRgb, 3.0, 0.08, 0.15, r));
}

void tinted_hit(const double p[3], const double normal[3], const TintedHit& h, uint32_t seed,
                Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const bool faced = normal[0] != 0 || normal[1] != 0 || normal[2] != 0;
  for (int i = 0; i < h.count; ++i) {
    double d[3];
    unit(r, d);
    if (faced) away_from(normal, d);
    Particle q = shine(p, h.rgb, 3.0, h.size_m, h.life_s, r);
    set_v(q, d, rnd(r, 0.3, 1.0) * h.speed);
    q.drag = 1.2f;
    q.fall = float(h.fall);
    q.streak = 0.02f;
    out->push_back(q);
  }
}

void bfg_burst(const double p[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 160; ++i) {
    double d[3];
    unit(r, d);
    Particle q = shine(p, kBfgRgb, 3.0, rnd(r, 0.06, 0.14), rnd(r, 0.6, 1.2), r);
    set_v(q, d, rnd(r, 2.0, 7.0));
    q.drag = 1.5f;
    out->push_back(q);
  }
}

}  // namespace shooters_edge::effects
