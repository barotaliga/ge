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
  a.crinkle_m = 0;
  a.crawl = 0;
  // A band of its colour, seen through: all sheath, whose light keeps its colour (a core whitens
  // toward its middle, and a red laser read as a pale thread).
  a.core_m = width_m;
  a.core_keys = a.core_cd = 0;
  a.glow_m = width_m * 1.8f;
  a.glow_keys = 0.45f;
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
  a.glow_m = width_m * 1.5f;
  a.glow_keys = 0.1f;
  a.crinkle_m = 0.03f;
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
    q.albedo = 0;  // its own colour to the end
    q.streak = 0.02f;
    out->push_back(q);
  }
}

// Two kinds of what the charge lets go: threads flung out fast, too thin to be anything but a line,
// and a few motes that hang in the air it heated, riding its eddies until they are spent.
void bfg_burst(const double p[3], const double* normal, uint32_t seed, Particles* out, int motes) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < motes; ++i) {
    double d[3];
    unit(r, d);
    if (normal != nullptr) away_from(normal, d);
    const bool hangs = i % 4 == 0;
    const double life = hangs ? rnd(r, 0.5, 1.1) : rnd(r, 0.2, 0.55);
    Particle q = hangs ? shine(p, kBfgRgb, 5.0, rnd(r, 0.025, 0.05), life, r)
                       : shine(p, kBfgRgb, 8.0, rnd(r, 0.008, 0.018), life, r);
    set_v(q, d, hangs ? rnd(r, 1.5, 5.0) : rnd(r, 6.0, 16.0));
    q.drag = hangs ? 2.5f : 3.5f;
    q.streak = hangs ? 0.0f : 0.03f;
    q.glow = hangs ? 1.0f : 0.0f;
    q.swirl = hangs ? 1.2f : 0.0f;
    q.albedo = 0;  // it goes out, it does not turn to ash
    out->push_back(q);
  }
}

}  // namespace shooters_edge::effects
