// Quake II's effects' particles (effects.hpp): its teleports, items back and player flashes, specks
// and splashes, bubbles, force walls, steam, trails, trackers, nukes, heat rings, flies and lava.
//
// ge:summary Quake II's effects' particles: teleports, specks, bubbles, trails, trackers, flies
// ge:keywords effects q2 particles q2_trail q2_specks q2_bubbles q2_teleport_burst q2_tracker
// ge:keywords q2_flies q2_steam
// ge:skill render shooter
// ge:test tests/shooters_edge_effects_test.cpp
#include "brush/srgb.hpp"
#include "shooters_edge/app/effects.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/prng.hpp"
#include "shooters_edge/app/classic_particles.hpp"
#include "shooters_edge/app/effects_internal.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using ge::render::Particle;

using namespace detail::effects;

namespace {

// A speck of Quake II's at `p` + (x, y, z) map units (x, y the plan, z up), its velocity (x, y,
// z) units/s, falling at `g` units/s^2.
Particle q2_speck(const double p[3], double x, double y, double z, const double v[3], double g,
                  Palette pal, int index, double life) {
  const double q[3] = {p[0] + x * kUnit, p[1] + z * kUnit, p[2] + y * kUnit};
  Particle s = speck(q, pal, index, 0, 0, life);
  s.v[0] = float(v[0] * kUnit);
  s.v[1] = float(v[2] * kUnit);  // the plan is x/z, y up
  s.v[2] = float(v[1] * kUnit);
  s.fall = float(g / 40) * kFall;
  return s;
}

// The stretch `from` .. `to` (engine metres) in map units' axes (x, y the plan, z up): its
// length in units and its way, a unit long.
double q2_stretch(const double from[3], const double to[3], double way[3]) {
  const double d[3] = {(to[0] - from[0]) / kUnit, (to[2] - from[2]) / kUnit,
                       (to[1] - from[1]) / kUnit};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  for (int k = 0; k < 3; ++k) way[k] = len > 1e-9 ? d[k] / len : 0;
  return len;
}

// `n` specks on a sphere of `radius_u` round `p`, moving out at `speed` units a second, each of a
// colour `colour(r)` and a life `life(r)`.
template <class Colour, class Life>
void q2_sphere(const double p[3], int n, double radius_u, double speed, uint32_t seed, Palette pal,
               Particles* out, Colour colour, Life life) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < n; ++i) {
    const double h = rnd(r, -1, 1), turn = rnd(r, 0, 2 * 3.14159265358979323846);
    const double flat = std::sqrt(std::max(0.0, 1 - h * h));
    const double d[3] = {flat * std::cos(turn), flat * std::sin(turn), h};
    const double v[3] = {d[0] * speed, d[1] * speed, d[2] * speed};
    const int c = colour(r);
    out->push_back(
        q2_speck(p, d[0] * radius_u, d[1] * radius_u, d[2] * radius_u, v, 0, pal, c, life(r)));
  }
}

}  // namespace

void q2_teleport_burst(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = -16; i <= 16; i += 4)
    for (int j = -16; j <= 16; j += 4)
      for (int k = -16; k <= 32; k += 4) {
        const double l = std::sqrt(double(i * i + j * j + k * k));
        const double speed = 50 + pick(r, 64);
        double v[3] = {0, 0, 0};
        if (l > 0) {  // the plan's two axes swapped in the way it flies
          v[0] = j / l * speed;
          v[1] = i / l * speed;
          v[2] = k / l * speed;
        }
        const double x = i + pick(r, 4), y = j + pick(r, 4), z = k + pick(r, 4);
        const double life = 0.30 + 0.02 * pick(r, 8);
        out->push_back(q2_speck(p, x, y, z, v, 80, pal, 7 + pick(r, 8), life));
      }
}

void q2_boss_teleport(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  constexpr int kColours[4] = {16, 104, 168, 144};
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 4096; ++n) {
    const double a = 2 * 3.14159265358979 * pick(r, 1024) / 1023, c = std::cos(a), sn = std::sin(a);
    const double d = pick(r, 32), out_v = 70 + pick(r, 64);
    const double v[3] = {c * out_v, sn * out_v, -100.0 + pick(r, 32)};
    const double life = (0.5 + 0.3 * rnd(r, 0, 1)) / 0.3;
    const int colour = kColours[pick(r, 4)];
    Particle s = q2_speck(p, c * d, sn * d, 8 + pick(r, 90), v, 0, pal, colour, life);
    s.accel[0] = float(-c * 100 * kUnit);  // the plan is x/z, y up
    s.accel[1] = float(160 * kUnit);
    s.accel[2] = float(-sn * 100 * kUnit);
    out->push_back(s);
  }
}

void q2_item_back(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 64; ++n) {
    const double x = rnd(r, -8, 8), y = rnd(r, -8, 8), z = rnd(r, -8, 8);
    const double v[3] = {rnd(r, -8, 8), rnd(r, -8, 8), rnd(r, -8, 8)};
    const double life = rnd(r, 1.0, 1.3);
    out->push_back(q2_speck(p, x, y, z, v, 16, pal, 212 + pick(r, 4), life));
  }
}

void q2_specks(const double p[3], const double normal[3], int count, int colour, int reach,
               bool vary, uint32_t seed, Palette pal, Particles* out, double fall) {
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < count; ++n) {
    const double d = pick(r, std::max(reach, 1));  // out along the face, the same on every axis
    const double x = rnd(r, -4, 4) + d * normal[0], y = rnd(r, -4, 4) + d * normal[1],
                 z = rnd(r, -4, 4) + d * normal[2];
    const double v[3] = {rnd(r, -20, 20), rnd(r, -20, 20), rnd(r, -20, 20)};
    const int index = vary ? (colour + pick(r, 8)) & 0xff : colour & 0xff;
    out->push_back(q2_speck(p, x, y, z, v, fall, pal, index, rnd(r, 0.5, 0.8)));
  }
}

void q2_player_flash(const double p[3], Q2Arrival kind, uint32_t seed, Palette pal,
                     Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const int base = kind == kSqLogin ? 208 : kind == kSqLogout ? 64 : 224;
  for (int n = 0; n < 500; ++n) {
    const double x = rnd(r, -16, 16), y = rnd(r, -16, 16), z = rnd(r, -24, 32);
    const double v[3] = {rnd(r, -20, 20), rnd(r, -20, 20), rnd(r, -20, 20)};
    const double life = rnd(r, 1.0, 1.3);
    out->push_back(q2_speck(p, x, y, z, v, 80, pal, base + pick(r, 8), life));
  }
}

void q2_fountain(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 8; ++n) {
    const double x = rnd(r, -16, 16), y = rnd(r, -16, 16), z = -1 - pick(r, 8);
    const double v[3] = {0, 0, 80.0 + pick(r, 8)};
    out->push_back(q2_speck(p, x, y, z, v, 80, pal, 219, 2));
  }
}

void q2_blaster_specks(const double p[3], const double normal[3], uint32_t seed, Palette pal,
                       Particles* out, int colour) {
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 40; ++n) {
    const double d = pick(r, 16);  // out along the face, the same on every axis
    const double x = pick(r, 8) - 4 + d * normal[0], y = pick(r, 8) - 4 + d * normal[1],
                 z = pick(r, 8) - 4 + d * normal[2];
    const double v[3] = {normal[0] * 30 + rnd(r, -40, 40), normal[1] * 30 + rnd(r, -40, 40),
                         normal[2] * 30 + rnd(r, -40, 40)};
    const double life = rnd(r, 0.5, 0.8);
    out->push_back(q2_speck(p, x, y, z, v, 80, pal, (colour + pick(r, 8)) & 0xff, life));
  }
}

void q2_blast_specks(const double p[3], int colour, uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 256; ++n) {
    const double x = pick(r, 32) - 16, y = pick(r, 32) - 16, z = pick(r, 32) - 16;
    const double v[3] = {pick(r, 384) - 192.0, pick(r, 384) - 192.0, pick(r, 384) - 192.0};
    const double life = rnd(r, 0.625, 1.0);
    out->push_back(q2_speck(p, x, y, z, v, 80, pal, (colour + pick(r, 8)) & 0xff, life));
  }
}

void q2_bubbles(const double from[3], const double to[3], bool second, uint32_t seed, Palette pal,
                Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  const double step = second ? 8 : 32, drift = second ? 10 : 5, rise = second ? 20 : 6;
  for (int i = 0; i * step < len; ++i) {
    const double d = i * step;
    const double x = d * way[0] + rnd(r, -2, 2), y = d * way[1] + rnd(r, -2, 2);
    const double z = d * way[2] + rnd(r, -2, 2) - (second ? 4 : 0);
    const double v[3] = {rnd(r, -drift, drift), rnd(r, -drift, drift),
                         rnd(r, -drift, drift) + rise};
    const double life = second ? rnd(r, 1.0, 1.1) : rnd(r, 1.0, 1.2);
    out->push_back(q2_speck(from, x, y, z, v, 0, pal, 4 + pick(r, 8), life));
  }
}

void q2_rising_bubbles(const double from[3], const double to[3], bool second, uint32_t seed,
                       std::vector<RisingBubble>* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  double way[3];
  for (int k = 0; k < 3; ++k) way[k] = len > 1e-9 ? d[k] / len : 0;
  const double step = second ? 8 : 32, drift = second ? 10 : 5, rise = second ? 20 : 6;
  for (int i = 0; i * step < len; ++i) {  // the draws in q2_bubbles' order
    const double at = i * step;
    RisingBubble b;
    b.at[0] = from[0] + at * way[0] + rnd(r, -2, 2);
    b.at[1] = from[1] + at * way[1] + rnd(r, -2, 2);
    b.at[2] = from[2] + at * way[2] + rnd(r, -2, 2) - (second ? 4 : 0);
    b.vel[0] = rnd(r, -drift, drift);
    b.vel[1] = rnd(r, -drift, drift);
    b.vel[2] = rnd(r, -drift, drift) + rise;
    b.life = second ? rnd(r, 1.0, 1.1) : rnd(r, 1.0, 1.2);
    pick(r, 8);  // the speck's grey, drawn here too so both keep one stream
    out->push_back(b);
  }
}

void rising_bubble_at(const RisingBubble& b, double age, double out[3]) {
  for (int k = 0; k < 3; ++k) out[k] = b.at[k] + b.vel[k] * age;
}

void q2_force_wall(const double from[3], const double to[3], int colour, uint32_t seed, Palette pal,
                   Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  for (int i = 0; i * 4 < len; ++i) {
    const double d = i * 4;
    if (rnd(r, 0, 1) <= 0.3) continue;
    const double x = d * way[0] + rnd(r, -3, 3), y = d * way[1] + rnd(r, -3, 3),
                 z = d * way[2] + rnd(r, -3, 3);
    const double v[3] = {0, 0, -40 - rnd(r, -10, 10)};
    out->push_back(q2_speck(from, x, y, z, v, 0, pal, colour & 0xff, rnd(r, 3.0, 3.5)));
  }
}

void q2_steam(const double p[3], const double jet[3], int count, int colour, double fall,
              uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double mag = std::sqrt(jet[0] * jet[0] + jet[1] * jet[1] + jet[2] * jet[2]);
  if (mag <= 0) return;
  const double d[3] = {jet[0] / mag, jet[1] / mag, jet[2] / mag};
  // Two axes across the jet: one off the axis it is least along, then their cross product.
  const double a[3] = {std::abs(d[0]) < 0.9 ? 1.0 : 0.0, std::abs(d[0]) < 0.9 ? 0.0 : 1.0, 0};
  double u[3] = {d[1] * a[2] - d[2] * a[1], d[2] * a[0] - d[0] * a[2], d[0] * a[1] - d[1] * a[0]};
  const double ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  for (double& c : u) c /= ul;
  const double w[3] = {d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2],
                       d[0] * u[1] - d[1] * u[0]};
  for (int n = 0; n < count; ++n) {
    const double x = mag * 0.1 * rnd(r, -1, 1), y = mag * 0.1 * rnd(r, -1, 1),
                 z = mag * 0.1 * rnd(r, -1, 1);
    const double cu = rnd(r, -1, 1) * mag / 3, cw = rnd(r, -1, 1) * mag / 3;
    double v[3];
    for (int k = 0; k < 3; ++k) v[k] = d[k] * mag + cu * u[k] + cw * w[k];
    const double life = rnd(r, 0.5, 0.8);
    out->push_back(q2_speck(p, x, y, z, v, fall, pal, (colour + pick(r, 8)) & 0xff, life));
  }
}

void q2_blue_hit(const double p[3], const double way[3], uint32_t seed, Palette pal,
                 Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 40; ++n) {
    const double d = pick(r, 16);
    const double x = pick(r, 8) - 4 + d * way[0], y = pick(r, 8) - 4 + d * way[1],
                 z = pick(r, 8) - 4 + d * way[2];
    double v[3];
    for (int k = 0; k < 3; ++k) v[k] = way[k] * 30 + rnd(r, -40, 40);
    const double life = rnd(r, 0.5, 0.8);
    out->push_back(q2_speck(p, x, y, z, v, 80, pal, 224 + pick(r, 8), life));
  }
}

void q2_widow_splash(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  constexpr int kColours[4] = {16, 104, 168, 144};
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 256; ++n) {
    // A way uniform on the sphere: a height and a turn.
    const double h = rnd(r, -1, 1), turn = rnd(r, 0, 2 * 3.14159265358979323846);
    const double flat = std::sqrt(std::max(0.0, 1 - h * h));
    const double d[3] = {flat * std::cos(turn), flat * std::sin(turn), h};
    const double v[3] = {d[0] * 40, d[1] * 40, d[2] * 40};
    const double life = rnd(r, 0.625, 1.0);
    out->push_back(
        q2_speck(p, d[0] * 45, d[1] * 45, d[2] * 45, v, 0, pal, kColours[pick(r, 4)], life));
  }
}

void q2_column_trail(const double from[3], const double to[3], int colour, uint32_t seed,
                     Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  for (int i = 0; i * 5 < len; ++i) {
    const double d = i * 5;
    const double x = d * way[0] + rnd(r, -16, 16), y = d * way[1] + rnd(r, -16, 16),
                 z = d * way[2] + rnd(r, -16, 16);
    const double v[3] = {rnd(r, -5, 5), rnd(r, -5, 5), rnd(r, -5, 5)};
    out->push_back(q2_speck(from, x, y, z, v, 0, pal, colour, rnd(r, 0.8, 1.0)));
  }
}

void q2_ion_trail(const double from[3], const double to[3], int& side, uint32_t seed, Palette pal,
                  Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  for (int i = 0; i * 5 < len; ++i) {
    const double d = i * 5;
    side = -side;
    const double v[3] = {10.0 * (side < 0 ? -1 : 1), 0, 0};
    const double life = rnd(r, 0.15, 0.25);
    out->push_back(
        q2_speck(from, d * way[0], d * way[1], d * way[2], v, 0, pal, 228 + pick(r, 4), life));
  }
}

constexpr double kOneFrameS = 1.0 / 60;  // a speck drawn for one frame

void q2_trap(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 13; ++i) {
    const double v[3] = {rnd(r, -15, 15), rnd(r, -15, 15), rnd(r, -15, 15)};
    const double life = rnd(r, 0.3, 0.5);
    const double z = -14 + 5 * i + rnd(r, -1, 1), y = rnd(r, -1, 1), x = rnd(r, -1, 1);
    out->push_back(q2_speck(p, x, y, z, v, -80, pal, 224, life));
  }
  for (int i = 0; i < 8; ++i) {
    const double o[3] = {(i & 1) != 0 ? 2.0 : -2.0, (i & 2) != 0 ? 2.0 : -2.0,
                         (i & 4) != 0 ? 2.0 : -2.0};
    // Thrown along the offset with x and y swapped, 50 to 113 units a second.
    const double len = std::sqrt(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
    const double speed = 50 + pick(r, 64);
    const double v[3] = {o[1] / len * speed, o[0] / len * speed, o[2] / len * speed};
    const double life = 0.30 + 0.02 * pick(r, 8);
    const int colour = 224 + pick(r, 4);
    double at[3];
    for (int k = 2; k >= 0; --k) {
      const int far = pick(r, 24);
      at[k] = o[k] + far * rnd(r, -1, 1);
    }
    out->push_back(q2_speck(p, at[0], at[1], at[2], v, 80, pal, colour, life));
  }
}

void q2_tracker_trail(const double from[3], const double to[3], uint32_t seed, Palette pal,
                      Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  // "Up" square to the flight: the world's up less its share along the way, else the world's y.
  double up[3] = {-way[2] * way[0], -way[2] * way[1], 1 - way[2] * way[2]};
  double ul = std::sqrt(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
  if (ul < 1e-6) up[0] = 0, up[1] = 1, up[2] = 0, ul = 1;
  for (double& c : up) c /= ul;
  const double v[3] = {0, 0, 5};
  int side = pick(r, 2) != 0 ? 1 : -1;
  for (int i = 0; i * 3 < len; ++i) {
    const double d = i * 3.0;
    const double off = side * 8 * std::cos(d * 3.14159265358979323846 / 64);
    side = -side;
    out->push_back(q2_speck(from, d * way[0] + off * up[0], d * way[1] + off * up[1],
                            d * way[2] + off * up[2], v, 0, pal, 0, 0.5));
  }
}

void q2_tracker_shell(const double p[3], double radius_u, uint32_t seed, Palette pal,
                      Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double zero[3] = {0, 0, 0};
  for (int n = 0; n < 300; ++n) {
    const double h = rnd(r, -1, 1), turn = rnd(r, 0, 2 * 3.14159265358979323846);
    const double flat = std::sqrt(std::max(0.0, 1 - h * h));
    out->push_back(q2_speck(p, flat * std::cos(turn) * radius_u, flat * std::sin(turn) * radius_u,
                            h * radius_u, zero, 0, pal, 0, kOneFrameS));
  }
}

void q2_power_splash(const double p[3], double radius_u, uint32_t seed, Palette pal,
                     Particles* out) {
  q2_sphere(
      p, 256, radius_u, 40, seed, pal, out, [](Rng& r) { return 208 + pick(r, 4); },
      [](Rng& r) { return rnd(r, 0.5, 0.8); });
}

void q2_beam_out(const double p[3], double ratio, uint32_t seed, Palette pal, Particles* out) {
  constexpr int kColours[4] = {16, 104, 168, 144};
  q2_sphere(
      p, 300, 45 * ratio, 0, seed, pal, out, [&](Rng& r) { return kColours[pick(r, 4)]; },
      [](Rng&) { return kOneFrameS; });
}

void q2_tracker_burst(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int n = 0; n < 128; ++n) {
    const double x = pick(r, 32) - 16, y = pick(r, 32) - 16, z = pick(r, 32) - 16;
    const double v[3] = {pick(r, 256) - 128.0, pick(r, 256) - 128.0, pick(r, 256) - 128.0};
    out->push_back(q2_speck(p, x, y, z, v, 80, pal, 0, (0.6 + 0.2 * rnd(r, 0, 1)) / 0.4));
  }
}

void q2_nuke_blast(const double p[3], double ratio, uint32_t seed, Palette pal, Particles* out) {
  q2_sphere(
      p, 700, 200 * ratio, 0, seed, pal, out, [](Rng& r) { return 110 + 2 * pick(r, 4); },
      [](Rng&) { return kOneFrameS; });
}

void q2_monster_beam_shell(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  q2_sphere(
      p, 40, 10, 0, seed, pal, out, [](Rng&) { return 0xe0; }, [](Rng&) { return kOneFrameS; });
}

void q2_heat_rings(const double p[3], const double way[3], const double right[3],
                   const double up[3], double length, double phase, uint32_t seed, Palette pal,
                   Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double zero[3] = {0, 0, 0};
  for (int step = 0; phase + 32.0 * step < length; ++step) {
    const double d = phase + 32.0 * step;
    const double radius = 1.5 * (d < 10 ? std::floor(d) / 10 : 1);
    for (int k = 0; k < 20; ++k) {
      const double a = k * 3.14159265358979323846 / 10;
      const double c = std::cos(a) * radius, sn = std::sin(a) * radius;
      double o[3];
      for (int i = 0; i < 3; ++i) o[i] = way[i] * d + right[i] * c + up[i] * sn;
      Particle q = q2_speck(p, o[0], o[1], o[2], zero, 0, pal, 216 + pick(r, 8), kOneFrameS);
      q.opacity = 0.5f;
      out->push_back(q);
    }
  }
}

Light q2_point_light(const double p[3], double radius_u, double red, double green, double blue) {
  Light l;
  for (int k = 0; k < 3; ++k) l.pos[k] = p[k];
  l.radius = radius_u * kUnit;
  const double level = radius_u / 128;
  l.colour[0] = red * level, l.colour[1] = green * level, l.colour[2] = blue * level;
  l.casts = red + green + blue > 0;  // one that darkens throws no shadow
  return l;
}

void q2_trail(const double from[3], const double to[3], Q2Trail kind, int& count, uint32_t seed,
              Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  // The spread, by how far it has flown when this frame starts: widest at first.
  const double spread = count > 900 ? 4 : count > 800 ? 2 : 1;
  const double drift = count > 900 ? 15 : count > 800 ? 10 : 5;
  const bool blood = kind != Q2Trail::smoke;
  const int reds = kind == Q2Trail::green_blood ? 219 : 232;  // a green gib's 219..226
  const int tries = static_cast<int>(std::ceil(len / kSqTrailAttemptUnits));
  for (int k = 0; k < tries; ++k) {
    const double gone = k * kSqTrailAttemptUnits;
    const bool shown = pick(r, 1024) < count;
    count = std::max(kSqTrailFloor, count - kSqTrailFade);
    if (!shown) continue;
    const double x = gone * way[0] + rnd(r, -spread, spread);
    const double y = gone * way[1] + rnd(r, -spread, spread);
    const double z = gone * way[2] + rnd(r, -spread, spread);
    double v[3] = {rnd(r, -drift, drift), rnd(r, -drift, drift), rnd(r, -drift, drift)};
    if (blood) {
      v[2] -= 40;  // thrown down, then no gravity
      const double life = rnd(r, 1.0, 1.4);
      out->push_back(q2_speck(from, x, y, z, v, 0, pal, reds + pick(r, 8), life));
    } else {  // smoke, rising
      const double life = rnd(r, 1.0, 1.2);
      out->push_back(q2_speck(from, x, y, z, v, -40, pal, 4 + pick(r, 8), life));
    }
  }
}

void q2_rocket_fire(const double from[3], const double to[3], uint32_t seed, Palette pal,
                    Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  for (int k = 0; k < static_cast<int>(std::ceil(len)); ++k) {
    const double gone = k;
    if (pick(r, 8) != 0) continue;
    const double x = gone * way[0] + rnd(r, -5, 5), y = gone * way[1] + rnd(r, -5, 5),
                 z = gone * way[2] + rnd(r, -5, 5);
    const double v[3] = {rnd(r, -20, 20), rnd(r, -20, 20), rnd(r, -20, 20)};
    const double life = rnd(r, 1.0, 1.2);
    out->push_back(q2_speck(from, x, y, z, v, 80, pal, 220 + pick(r, 4), life));
  }
}

void q2_bolt_trail(const double from[3], const double to[3], uint32_t seed, Palette pal,
                   Particles* out) {
  Rng r = ge::core::make_rng(seed);
  double way[3];
  const double len = q2_stretch(from, to, way);
  for (int k = 0; k < static_cast<int>(std::ceil(len / 5)); ++k) {
    const double gone = 5.0 * k;
    const double x = gone * way[0] + rnd(r, -1, 1), y = gone * way[1] + rnd(r, -1, 1),
                 z = gone * way[2] + rnd(r, -1, 1);
    const double v[3] = {rnd(r, -5, 5), rnd(r, -5, 5), rnd(r, -5, 5)};
    out->push_back(q2_speck(from, x, y, z, v, 0, pal, 224, rnd(r, 0.3, 0.5)));
  }
}

int q2_flies_count(double since_s) {
  const auto n = static_cast<int64_t>(since_s * 1000);
  constexpr int64_t kRamp = 20000, kCycle = 60000;
  if (n < kRamp) return static_cast<int>(std::max<int64_t>(0, n) * kSqFliesMax / kRamp);
  const int64_t left = kCycle - n;
  if (left < kRamp) return static_cast<int>(std::max<int64_t>(0, left) * kSqFliesMax / kRamp);
  return kSqFliesMax;
}

void q2_flies(const double at[3], double t, double since_s, double life, Palette pal,
              Particles* out) {
  // Each fly's two turning rates (0 to 2.55 radians a second), the same for every corpse.
  static const auto kRates = [] {
    std::array<std::array<double, 2>, kSqFliesMax> rates{};
    Rng r = ge::core::make_rng(0x666c6965u);
    for (auto& f : rates)
      for (double& v : f) v = pick(r, 256) * 0.01;
    return rates;
  }();
  const auto& dirs = ge::classic::protocol::directions();
  const int count = q2_flies_count(since_s);
  for (int i = 0; i < count; i += 2) {
    const double a = kRates[size_t(i)][0], b = kRates[size_t(i)][1];
    const double yaw = t * a, pitch = t * b;
    const double cp = std::cos(pitch), sp = std::sin(pitch), cy = std::cos(yaw), sy = std::sin(yaw);
    const double fwd[3] = {cp * cy, cp * sy, -sp};
    const double swing = 64 * std::sin(t + i), swing_v = 64 * std::cos(t + i);
    const auto& n = dirs[size_t(i)];
    // Where it is and how fast it goes there (so a speck living a frame or two stays on its path).
    const double fwd_v[3] = {-sp * b * cy - cp * sy * a, -sp * b * sy + cp * cy * a, -cp * b};
    double p[3], v[3];
    for (int k = 0; k < 3; ++k) {
      p[k] = n[size_t(k)] * swing + fwd[k] * 16;
      v[k] = n[size_t(k)] * swing_v + fwd_v[k] * 16;
    }
    out->push_back(q2_speck(at, p[0], p[1], p[2], v, 0, pal, 0, life));
  }
}

void lava_splash(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = -16; i < 16; ++i)
    for (int j = -16; j < 16; ++j) {
      const double dx = j * 8 + rnd(r, 0, 8), dz = i * 8 + rnd(r, 0, 8);
      const double q[3] = {p[0] + dx * kUnit, p[1] + rnd(r, 0, 64) * kUnit, p[2] + dz * kUnit};
      const int c = 224 + pick(r, 8);
      const double life = 2 + 0.02 * pick(r, 32);
      Particle s = speck(q, pal, c, 0, 0, life);
      const double l = std::sqrt(dx * dx + dz * dz + 256.0 * 256.0);
      const double v = rnd(r, 50, 114) * kUnit;
      s.v[0] = float(dx / l * v);
      s.v[1] = float(256.0 / l * v);
      s.v[2] = float(dz / l * v);
      mark_classic(s, ClassicKind::fall, 0, c, life);
      out->push_back(s);
    }
}

}  // namespace shooters_edge::effects
