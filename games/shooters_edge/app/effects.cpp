// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later): the specks' palette ramps.
// Shooter's Edge's effects (effects.hpp): each classic trail's and burst's particles, the lights,
// the screen's blend, and the warp's dust.
//
// ge:summary Shooter's Edge's effects: classic trails and bursts, the lights, the screen blend,
// ge:summary warp dust
// ge:keywords effects particles trail explosion speck palette ramp blood teleport lava screen-blend
// ge:keywords dust dust_off dust_in ash flakes warp_field
// ge:skill render shooter
// ge:test tests/shooters_edge_effects_test.cpp
#include "shooters_edge/app/effects.hpp"
#include "brush/srgb.hpp"

#include <algorithm>

#include <array>
#include <cmath>
#include <limits>

#include "core/prng.hpp"
#include "shooters_edge/app/classic_particles.hpp"
#include "shooters_edge/app/effects_internal.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using ge::render::Particle;

using namespace detail::effects;

namespace detail::effects {

double rnd(Rng& r, double lo, double hi) { return ge::core::range(r, lo, hi); }

int pick(Rng& r, int n) { return std::min(int(rnd(r, 0, n)), n - 1); }

float grey_of(const float rgb[3]) { return 0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2]; }

Particle at(const double p[3]) {
  Particle q{};
  for (int k = 0; k < 3; ++k) q.p[k] = float(p[k]);
  return q;
}

Particle speck(const double p[3], Palette pal, int index, int to, double drift, double life) {
  Particle q = at(p);
  palette_rgb(pal, index, q.tint);
  float end[3];
  palette_rgb(pal, to, end);
  q.albedo = grey_of(end);
  q.kelvin = -1;  // shining, as a fullbright texel
  q.cool_s = float(drift);
  q.life = float(life);
  q.size = kSpeck;
  q.opacity = 1;
  q.fall = kFall;
  return q;
}

void turn(const float q[4], bool back, const double v[3], double out[3]) {
  const double s = back ? -1 : 1, x = s * q[0], y = s * q[1], z = s * q[2], w = q[3];
  const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                       2 * (x * v[1] - y * v[0])};
  out[0] = v[0] + w * t[0] + (y * t[2] - z * t[1]);
  out[1] = v[1] + w * t[1] + (z * t[0] - x * t[2]);
  out[2] = v[2] + w * t[2] + (x * t[1] - y * t[0]);
}

}  // namespace detail::effects

namespace {

// The palette's ramps the classic specks run along (classic_particles.hpp).
constexpr const int (&kRamp1)[8] = kClassicRamp1;
constexpr const int (&kRamp2)[8] = kClassicRamp2;
constexpr const int (&kRamp3)[6] = kClassicRamp3;

// A point jittered by up to `j` units each way.
void jitter(Rng& r, const double p[3], double j, double out[3]) {
  for (int k = 0; k < 3; ++k) out[k] = p[k] + rnd(r, -j, j) * kUnit;
}

void trail(const double from[3], const double to[3], uint32_t seed, bool rocket, Palette pal,
           Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  const int n = std::max(1, int(len / kTrailStep));
  for (int i = 0; i < n; ++i) {
    const double t = (i + rnd(r, 0, 1)) / n;
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    double q[3];
    jitter(r, p, 3, q);
    // Along the fire ramp at 5 steps a second, from its start (a rocket's at its orange, a
    // grenade's at its greys), rising as warm air does.
    const int r0 = rocket ? pick(r, 4) : 2 + pick(r, 4);
    Particle s = speck(q, pal, kRamp3[r0], kRamp3[5], rocket && r0 < 2 ? 0.3 : 0, (6 - r0) / 5.0);
    s.fall = -kFall;
    mark_classic(s, ClassicKind::fire, r0, kRamp3[r0], 2);
    out->push_back(s);
  }
}

// A classic dynamic light of `radius_u` map units: as strong at its middle as the classic's
// (its radius over 128 of the lightmaps' units, a white a shade warm).
Light classic_light(const double p[3], double radius_u) {
  Light l;
  for (int k = 0; k < 3; ++k) l.pos[k] = p[k];
  l.radius = radius_u * kUnit;
  const double level = radius_u / 128;
  l.colour[0] = level, l.colour[1] = 0.95 * level, l.colour[2] = 0.85 * level;
  return l;
}

// A point of the body (its offset from `d.at`, world axes) and the share at which it appears.
struct BodyPoint {
  double off[3];
  double share;
};

BodyPoint body_point(const Dust& d, Rng& r) {
  double local[3], off[3];
  const size_t tris = d.skin.size() / 9;
  if (tris > 0) {
    // A triangle, then a point on it.
    const size_t k = std::min(tris - 1, size_t(rnd(r, 0, double(tris))));
    double a = rnd(r, 0, 1), b = rnd(r, 0, 1);
    if (a + b > 1) a = 1 - a, b = 1 - b;
    const float* t = &d.skin[k * 9];
    for (int c = 0; c < 3; ++c) local[c] = t[c] + a * (t[3 + c] - t[c]) + b * (t[6 + c] - t[c]);
    turn(d.rotation, false, local, off);
  } else {
    // Uniform over the ellipse by rejection, uniform up its height.
    double u = 0, v = 0;
    do {
      u = rnd(r, -1, 1);
      v = rnd(r, -1, 1);
    } while (u * u + v * v > 1);
    const double side[3] = {d.facing[2], 0, -d.facing[0]};
    const double h = rnd(r, d.low, d.high);
    for (int c = 0; c < 3; ++c)
      off[c] = side[c] * u * d.half_width + d.facing[c] * v * d.half_depth + (c == 1 ? h : 0);
    turn(d.rotation, true, off, local);
  }
  BodyPoint p;
  for (int c = 0; c < 3; ++c) p.off[c] = off[c];
  const float lf[3] = {float(local[0]), float(local[1]), float(local[2])};
  const float along =
      float(off[0] * d.warp.axis[0] + off[1] * d.warp.axis[1] + off[2] * d.warp.axis[2]);
  p.share = ge::render::warp_field(d.warp, lf, along) / (1 + ge::render::kWarpEdge);
  return p;
}

// A way of its own round the wind: up to `yaw` rad to either side, `lo` to `hi` rad up.
void scatter(const Dust& d, Rng& r, double yaw, double lo, double hi, double out[3]) {
  const double side[3] = {d.wind[2], 0, -d.wind[0]};
  const double a = rnd(r, -yaw, yaw), e = rnd(r, lo, hi);
  // Small angles: no trigonometry, the same bits everywhere.
  double l2 = 0;
  for (int k = 0; k < 3; ++k) {
    out[k] = d.wind[k] + side[k] * a + (k == 1 ? e : 0);
    l2 += out[k] * out[k];
  }
  const double l = std::sqrt(l2);
  for (int k = 0; k < 3; ++k) out[k] /= l;
}

// A flake of ash: near black and light, each its own size; a few still smoulder.
Particle flake(const double p[3], const double v[3], double life, Rng& r) {
  Particle q = at(p);
  for (int k = 0; k < 3; ++k) q.v[k] = float(v[k]);
  q.life = float(life);
  q.size = float(rnd(r, 0.01, 0.045));
  q.drag = 0;
  q.fall = 0;
  q.streak = 0;
  q.albedo = float(rnd(r, 0.02, 0.07));  // near black: ash, under the sky the pool lights it by
  q.opacity = float(rnd(r, 0.7, 1.0));
  // One in sixteen still smoulders a moment, so the ash reads in a dark room.
  const bool ember = rnd(r, 0, 1) < 1.0 / 16;
  q.kelvin = ember ? 1150.0f : 0.0f;
  q.cool_s = 0.35f;
  return q;
}

}  // namespace

void palette_rgb(Palette pal, int index, float out[3]) {
  index = std::clamp(index, 0, 255);
  for (int k = 0; k < 3; ++k) {
    const double c = pal.size() >= 768 ? pal[size_t(index) * 3 + size_t(k)] / 255.0 : index / 255.0;
    out[k] = float(ge::brush::srgb_decode(c));
  }
}

void rocket_trail(const double from[3], const double to[3], uint32_t seed, Palette pal,
                  Particles* out) {
  trail(from, to, seed, true, pal, out);
}

void grenade_trail(const double from[3], const double to[3], uint32_t seed, Palette pal,
                   Particles* out) {
  trail(from, to, seed, false, pal, out);
}

void explosion(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 1024; ++i) {
    double q[3];
    jitter(r, p, 16, q);
    const int r0 = pick(r, 4);
    // Half on the bright ramp at 10 steps a second, speeding out (x e^4t); half on the second
    // ramp at 15 a second, slowing (x e^-t).
    const bool fast = (i & 1) != 0;
    const double life = (8 - r0) / (fast ? 10.0 : 15.0);
    Particle s = fast ? speck(q, pal, kRamp1[r0], kRamp1[7], life * 0.45, life)
                      : speck(q, pal, kRamp2[r0], kRamp2[7], life * 0.6, life);
    for (int k = 0; k < 3; ++k) s.v[k] = float(rnd(r, -256, 256) * kUnit);
    s.drag = fast ? -4.0f : 1.0f;
    // The classic: both halves start at the bright ramp's first entry, stepping from `r0`.
    mark_classic(s, fast ? ClassicKind::explode : ClassicKind::explode2, r0, kRamp1[0], 5);
    out->push_back(s);
  }
}

void explosion2(const double p[3], int start, int length, uint32_t seed, Palette pal,
                Particles* out) {
  if (length <= 0) return;
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 512; ++i) {
    double q[3];
    jitter(r, p, 16, q);
    Particle s = speck(q, pal, (start + i % length) & 255, 0, 0, 0.3);
    for (int k = 0; k < 3; ++k) s.v[k] = float(rnd(r, -256, 256) * kUnit);
    s.drag = -4.0f;
    mark_classic(s, ClassicKind::blob, 0, (start + i % length) & 255, 0.3);
    out->push_back(s);
  }
}

void burst(const double p[3], int specks, int colour, const double way[3], uint32_t seed,
           Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < specks; ++i) {
    double q[3];
    jitter(r, p, 8, q);
    const int c = (colour & ~7) + pick(r, 8), tenths = pick(r, 5);
    Particle s = speck(q, pal, c, 0, 0, 0.1 * tenths + 0.02);
    for (int k = 0; k < 3; ++k) s.v[k] = float(way[k]);
    mark_classic(s, ClassicKind::fall, 0, c, 0.1 * tenths);
    out->push_back(s);
  }
}

void impact(const double p[3], int specks, uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double spread = specks > 130 ? 24 : specks > 20 ? 16 : 8;
  for (int i = 0; i < specks; ++i) {
    double q[3];
    jitter(r, p, spread, q);
    const int c = pick(r, 8), tenths = pick(r, 5);
    Particle s = speck(q, pal, c, 0, 0, 0.1 * tenths + 0.02);
    mark_classic(s, ClassicKind::fall, 0, c, 0.1 * tenths);
    out->push_back(s);
  }
}

void blood(const double p[3], int specks, bool arc, uint32_t seed, Palette pal, Particles* out,
           const double way[3]) {
  Rng r = ge::core::make_rng(seed);
  // A match's blood spreads wider the more there is (as a gunshot's dust does); a program's own
  // burst (`way`) always over 8 units each way.
  const double spread = way != nullptr ? 8 : specks > 130 ? 24 : specks > 20 ? 16 : 8;
  for (int i = 0; i < specks; ++i) {
    double q[3];
    jitter(r, p, spread, q);
    const int c = (arc ? 224 : 72) + pick(r, 8), tenths = pick(r, 5);
    Particle s = speck(q, pal, c, 0, 0, 0.1 * tenths + 0.02);
    if (way != nullptr)
      for (int k = 0; k < 3; ++k) s.v[k] = float(way[k]);
    mark_classic(s, ClassicKind::fall, 0, c, 0.1 * tenths);
    out->push_back(s);
  }
}

double blood_trail(const double from[3], const double to[3], double step, double carry,
                   uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  // The specks' places along the stretch: carry, carry + step, ... short of its length.
  const int n = len > carry ? static_cast<int>((len - carry) / step) + 1 : 0;
  for (int i = 0; i < n; ++i) {
    const double t = (carry + step * i) / len;
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    double q[3];
    jitter(r, p, 3, q);
    const int c = 67 + pick(r, 4);
    Particle s = speck(q, pal, c, 0, 0, 2);
    mark_classic(s, ClassicKind::fall, 0, c, 2);
    out->push_back(s);
  }
  return carry + step * n - len;
}

void teleport_splash(const double p[3], uint32_t seed, Palette pal, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = -16; i < 16; i += 4)
    for (int j = -16; j < 16; j += 4)
      for (int k = -24; k < 32; k += 4) {
        const double q[3] = {p[0] + (j + rnd(r, 0, 4)) * kUnit, p[1] + (k + rnd(r, 0, 4)) * kUnit,
                             p[2] + (i + rnd(r, 0, 4)) * kUnit};
        double d[3] = {8.0 * j, 8.0 * k, 8.0 * i};
        const double l = std::max(std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), 1e-6);
        const int c0 = 7 + pick(r, 8);
        const double life = 0.2 + 0.02 * pick(r, 8);
        Particle s = speck(q, pal, c0, 0, 0, life);
        const double v = rnd(r, 50, 114) * kUnit;
        for (int c = 0; c < 3; ++c) s.v[c] = float(d[c] / l * v);
        mark_classic(s, ClassicKind::fall, 0, c0, life);
        out->push_back(s);
      }
}

Light muzzle_light(const double p[3]) {
  Light l = classic_light(p, 200);
  l.group = kLightMuzzle;
  l.casts = true;  // every weapon's light throws shadows
  return l;
}

Light q2_arrival_light(const double p[3], Q2Arrival kind, uint32_t seed) {
  Rng r = ge::core::make_rng(seed);
  Light l = classic_light(p, 200 + pick(r, 32));
  const double level = l.colour[0];
  l.colour[0] = kind == kSqLogin ? 0 : level;
  l.colour[1] = kind == kSqLogout ? 0 : level;
  l.colour[2] = 0;
  return l;
}

Light rocket_light(const double p[3]) {
  Light l = classic_light(p, 200);
  l.group = kLightRocket;
  l.casts = true;
  return l;
}

bool explosion_light(const double p[3], double age, Light* out) {
  if (age < 0 || age >= kExplosionLight) return false;
  *out = classic_light(p, 350 - 300 * age);  // 350 units, shrinking 300 a second
  out->group = kLightExplosion;
  out->casts = true;  // a blast round a corner lights only what it sees (the high shadow stop)
  return true;
}

namespace {

// A figure's box as a vertical capsule: its middle's axis, as wide as the narrower side.
struct Upright {
  double a[3], b[3], r;
};
Upright upright_of(const ge::brush::app::CasterBox& box) {
  const double cx = 0.5 * (box.lo[0] + box.hi[0]), cz = 0.5 * (box.lo[2] + box.hi[2]);
  const double r = 0.5 * std::min(box.hi[0] - box.lo[0], box.hi[2] - box.lo[2]);
  const double y0 = box.lo[1] + r, y1 = std::max(box.hi[1] - r, y0);
  return {{cx, y0, cz}, {cx, y1, cz}, r};
}

bool holds(const ge::brush::app::CasterBox& box, const double p[3], double margin) {
  for (int i = 0; i < 3; i++)
    if (p[i] < box.lo[i] - margin || p[i] > box.hi[i] + margin) return false;
  return true;
}

// The share of the light along the segment from `p` to `q` (a light `size` m across at `q`) that
// passes capsule `c`: the segment's nearest point to the axis, softened over the penumbra the
// light's size casts that far from `p` (the engine's capsule shadows' rule).
double past_capsule(const Upright& c, const double p[3], const double q[3], double size) {
  double d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-6) return 1;
  for (double& v : d) v /= len;
  const double ab[3] = {c.b[0] - c.a[0], c.b[1] - c.a[1], c.b[2] - c.a[2]};
  const double ap[3] = {c.a[0] - p[0], c.a[1] - p[1], c.a[2] - p[2]};
  const double aa = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
  const double ad = ab[0] * d[0] + ab[1] * d[1] + ab[2] * d[2];
  const double denom = aa - ad * ad;
  double s = 0;
  if (denom > 1e-12) {
    const double apd = ap[0] * d[0] + ap[1] * d[1] + ap[2] * d[2];
    const double apab = ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2];
    s = std::clamp((ad * apd - apab) / denom, 0.0, 1.0);
  }
  double t = 0;
  for (int i = 0; i < 3; i++) t += (c.a[i] + ab[i] * s - p[i]) * d[i];
  t = std::clamp(t, 0.0, len);
  if (aa > 1e-12) {
    double back = 0;
    for (int i = 0; i < 3; i++) back += (p[i] + d[i] * t - c.a[i]) * ab[i];
    s = std::clamp(back / aa, 0.0, 1.0);
  }
  if (t <= 1e-3 || t >= len - 1e-3) return 1;
  double miss2 = 0;
  for (int i = 0; i < 3; i++) {
    const double e = p[i] + d[i] * t - (c.a[i] + ab[i] * s);
    miss2 += e * e;
  }
  const double miss = std::sqrt(miss2) - c.r;
  const double w = std::max(size * t / len, 0.02) + 0.02 * t;
  const double x = std::clamp((miss + w) / (2 * w), 0.0, 1.0);
  return x * x * (3 - 2 * x);
}

// A box's ball: its middle, and the square of a radius round all its capsule.
struct Round {
  double at[3], r2;
};
Round round_of(const ge::brush::app::CasterBox& box) {
  // A box flatter than it is wide holds a capsule that stands over its top (`upright_of`).
  const double wide = std::min(double(box.hi[0]) - box.lo[0], double(box.hi[2]) - box.lo[2]);
  Round r{};
  for (int i = 0; i < 3; i++) {
    double half = 0.5 * (double(box.hi[i]) - box.lo[i]);
    r.at[i] = 0.5 * (double(box.hi[i]) + box.lo[i]);
    if (i == 1) half = std::max(half, wide);
    r.r2 += half * half;
  }
  return r;
}

// Whether `box` stands so far from the way from `p` to `q` that no capsule in it takes any of the
// light (`past_capsule` 1): further than its own sphere and the widest the penumbra gets there.
bool well_clear(const ge::brush::app::CasterBox& box, const double p[3], const double q[3],
                double size) {
  const Round ball = round_of(box);
  double along = 0, len2 = 0, to[3], d[3];
  for (int i = 0; i < 3; i++) {
    to[i] = ball.at[i] - p[i];
    d[i] = q[i] - p[i];
    along += to[i] * d[i];
    len2 += d[i] * d[i];
  }
  const double s = len2 > 0 ? std::clamp(along / len2, 0.0, 1.0) : 0;
  double miss2 = 0;
  for (int i = 0; i < 3; i++) miss2 += (to[i] - s * d[i]) * (to[i] - s * d[i]);
  // The penumbra is at most the light's size and a fiftieth of the way; (r + w)^2 <= 2 (r^2 + w^2).
  const double w = std::max(size, 0.02) + 0.02 * std::sqrt(len2);
  return miss2 > 2.0 * (ball.r2 + w * w) + 1e-6;
}

}  // namespace

void FigureRounds::take(std::span<const ge::brush::app::CasterBox> figures) {
  for (std::vector<float>* v : {&x, &y, &z, &r2}) v->resize(figures.size());
  for (size_t i = 0; i < figures.size(); ++i) {
    const Round round = round_of(figures[i]);
    x[i] = float(round.at[0]), y[i] = float(round.at[1]), z[i] = float(round.at[2]);
    r2[i] = figures[i].lamp ? -std::numeric_limits<float>::max() : float(round.r2);
  }
}

namespace {

// Which of figures `first` to `first + n` may stand in the straight way from `p` to `q`: well_clear
// of each, in floats, with room for their rounding.
constexpr size_t kAtOnce = 32;
void may_stand_in(const FigureRounds& rounds, size_t first, size_t n, const double p[3],
                  const double q[3], double size, std::array<uint8_t, kAtOnce>& may) {
  const auto px = float(p[0]), py = float(p[1]), pz = float(p[2]);
  const auto dx = float(q[0] - p[0]), dy = float(q[1] - p[1]), dz = float(q[2] - p[2]);
  const float len2 = dx * dx + dy * dy + dz * dz;
  const float per = len2 > 0 ? 1 / len2 : 0;
  const float w = std::max(float(size), 0.02f) + 0.02f * std::sqrt(len2);
  const float *x = rounds.x.data() + first, *y = rounds.y.data() + first,
              *z = rounds.z.data() + first, *r2 = rounds.r2.data() + first;
  for (size_t i = 0; i < n; ++i) {
    const float tx = x[i] - px, ty = y[i] - py, tz = z[i] - pz;
    const float s = std::min(std::max((tx * dx + ty * dy + tz * dz) * per, 0.0f), 1.0f);
    const float ex = tx - s * dx, ey = ty - s * dy, ez = tz - s * dz;
    may[i] = uint8_t(ex * ex + ey * ey + ez * ez <= 2.0f * (r2[i] + w * w) + 0.01f);
  }
}

// The share of the light that passes `box` (figures_pass, one figure's).
double past_box(const ge::brush::app::CasterBox& box, const double lamp[3], const double p[3],
                const ge::water::Crossing& bent, double size) {
  if (box.lamp || (!bent.crosses && well_clear(box, p, lamp, size))) return 1;
  if (holds(box, p, 0.05) || holds(box, lamp, ge::brush::app::kLampMarginM)) return 1;
  const Upright c = upright_of(box);
  if (!bent.crosses) return past_capsule(c, p, lamp, size);
  // The point's half to the crossing (the light's size as it seems from that far), then the
  // lamp's half.
  const double whole = std::max(bent.near + bent.far, 1e-6);
  return past_capsule(c, p, bent.at, size * bent.far / whole) *
         past_capsule(c, bent.at, lamp, size);
}

}  // namespace

double figures_pass(std::span<const ge::brush::app::CasterBox> figures, const double lamp[3],
                    const double p[3], const ge::water::Crossing& bent, double size,
                    const FigureRounds* rounds) {
  double seen = 1;
  if (rounds != nullptr && rounds->x.size() == figures.size() && !bent.crosses) {
    std::array<uint8_t, kAtOnce> may;
    for (size_t first = 0; first < figures.size() && seen > 0; first += kAtOnce) {
      const size_t n = std::min(kAtOnce, figures.size() - first);
      may_stand_in(*rounds, first, n, p, lamp, size, may);
      for (size_t i = 0; i < n && seen > 0; ++i)
        if (may[i] != 0) seen *= past_box(figures[first + i], lamp, p, bent, size);
    }
    return seen;
  }
  for (const ge::brush::app::CasterBox& box : figures) {
    seen *= past_box(box, lamp, p, bent, size);
    if (seen <= 0) break;
  }
  return seen;
}

double lamps_hidden(const LightWay& way, const double p[3]) {
  if (way.figures.empty()) return 0;
  double full = 0, left = 0;
  for (const ge::brush::app::GpuLight& lamp : way.lamps) {
    if (lamp.info[2] > 0.5 || lamp.more[2] < 0.5)
      continue;  // a moment's light, or one casting none
    const double at[3] = {lamp.pos[0], lamp.pos[1], lamp.pos[2]};
    const double d = std::sqrt((at[0] - p[0]) * (at[0] - p[0]) + (at[1] - p[1]) * (at[1] - p[1]) +
                               (at[2] - p[2]) * (at[2] - p[2]));
    const double reach = lamp.pos[3];
    if (reach <= 0 || d >= reach) continue;
    const double strength =
        (0.2126 * lamp.colour[0] + 0.7152 * lamp.colour[1] + 0.0722 * lamp.colour[2]) *
        (1 - d / reach);
    if (strength <= 0) continue;
    const ge::water::Crossing bent = ge::water::light_across(at, p, way.pools);
    full += strength;
    left += strength * figures_pass(way.figures, at, p, bent, std::max(double(lamp.more[1]), 0.05),
                                    way.rounds);
  }
  return full > 0 ? kLampShare * (1 - left / full) : 0;
}

void dynamic_light_at(std::span<const Light> lights, const double w[3], double strength,
                      double rgb[3], double toward[3], int self, const LightWay* way) {
  constexpr double kLevelLuxel = 128.0 / 255.0;  // a light's level of 1, in the probe's units
  const auto length = [](const double v[3]) {
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  };
  std::fill_n(rgb, 3, 0.0);
  std::fill_n(toward, 3, 0.0);
  double pull[3] = {0, 0, 0};  // where the light comes from, each lamp weighed by what it gives
  for (const Light& lamp : lights) {
    if (self != 0 && lamp.entity == self) continue;
    const double away[3] = {lamp.pos[0] - w[0], lamp.pos[1] - w[1], lamp.pos[2] - w[2]};
    const double far = length(away);
    if (lamp.radius <= 0 || far >= lamp.radius) continue;
    double gain = (1 - far / lamp.radius) * strength * lamp.boost * kLevelLuxel;
    // Its way: bent across a pool's surface, darkened past the other figures.
    double from[3] = {away[0], away[1], away[2]};
    if (way != nullptr) {
      const ge::water::Crossing bent = ge::water::light_across(lamp.pos, w, way->pools);
      if (bent.crosses) {
        gain *= bent.share;
        for (int c = 0; c < 3; c++) from[c] = bent.from[c] * far;
      }
      if (!way->figures.empty())
        gain *= figures_pass(way->figures, lamp.pos, w, bent, 0.1, way->rounds);
    }
    double given = 0;
    for (int c = 0; c < 3; c++) {
      const double add = lamp.colour[c] * gain;
      rgb[c] += add;
      given += add;
    }
    if (far > 1e-6)
      for (int c = 0; c < 3; c++) pull[c] += from[c] / far * given;
  }
  if (const double size = length(pull); size > 1e-9)
    for (int c = 0; c < 3; c++) toward[c] = pull[c] / size;
}

double fade_hurt(double hurt, double dt) { return std::max(hurt - kHurtFade * dt, 0.0); }

double take_hurt(double hurt, double damage) { return std::min(hurt + 3 * damage, 150.0); }

void take_powers(Screen& s, int items) {
  s.power = (items & kItemQuad) != 0;
  s.shield = (items & kItemPent) != 0;
  s.suit = (items & kItemSuit) != 0;
  s.stealth = (items & kItemRing) != 0;
  s.powerup = s.power     ? Powerup::quad
              : s.suit    ? Powerup::suit
              : s.stealth ? Powerup::ring
              : s.shield  ? Powerup::pent
                          : Powerup::none;
}

void take_classic_hurt(double& strength, double rgb[3], double armour, double blood) {
  const double count = std::max(kHurtCountMin, 0.5 * armour + 0.5 * blood);
  strength = std::min(strength + 3 * count, kClassicHurtMost);
  const double tint[3][3] = {{200, 100, 100}, {220, 50, 50}, {255, 0, 0}};
  const int kind = armour > blood ? 0 : armour > 0 ? 1 : 2;
  for (int c = 0; c < 3; c++) rgb[c] = tint[kind][c];
}

double fade_bonus(double bonus, double dt, int64_t taken) {
  if (taken > 0) return kBonusFlash;
  return bonus > kBonusFade * dt ? bonus - kBonusFade * dt : 0;
}

void screen_blend(const Screen& s, double rgba[4], const BlendShares& k) {
  // Each layer mixed over the last: the medium, the powers, then the hurt on top.
  double c[3] = {0, 0, 0}, a = 0;
  const auto over = [&](double r, double g, double b, double share) {
    if (share <= 0) return;
    const double na = a + share * (1 - a);
    const double w = share / na;
    c[0] += (r - c[0]) * w;
    c[1] += (g - c[1]) * w;
    c[2] += (b - c[2]) * w;
    a = na;
  };
  if (s.classic) {
    // The original's four tints, colours of 255 at strengths of 255, in its order.
    const auto tint = [&](double r, double g, double b, double strength, double share) {
      over(r / 255, g / 255, b / 255, std::min(strength / 255, 1.0) * share);
    };
    switch (s.medium) {
      case Medium::water:
        tint(130, 80, 50, 128, k.content);
        break;
      case Medium::slime:
        tint(0, 25, 5, 150, k.content);
        break;
      case Medium::lava:
        tint(255, 80, 0, 150, k.content);
        break;
      case Medium::air:
        tint(s.air_rgb[0], s.air_rgb[1], s.air_rgb[2], s.air, k.content);
        break;
    }
    tint(s.hurt_rgb[0], s.hurt_rgb[1], s.hurt_rgb[2], s.hurt, k.damage);
    tint(215, 186, 69, s.bonus, 1);
    switch (s.powerup) {
      case Powerup::quad:
        tint(0, 0, 255, 30, k.quad);
        break;
      case Powerup::suit:
        tint(0, 255, 0, 20, k.suit);
        break;
      case Powerup::ring:
        tint(100, 100, 100, 100, k.ring);
        break;
      case Powerup::pent:
        tint(255, 255, 0, 30, k.pent);
        break;
      case Powerup::none:
        break;
    }
    rgba[0] = c[0], rgba[1] = c[1], rgba[2] = c[2], rgba[3] = std::min(a, 1.0);
    return;
  }
  switch (s.medium) {
    case Medium::water:
      over(0.16, 0.34, 0.38, 0.35 * k.content);
      break;
    case Medium::slime:
      over(0.22, 0.40, 0.06, 0.55 * k.content);
      break;
    case Medium::lava:
      over(0.92, 0.36, 0.04, 0.65 * k.content);
      break;
    case Medium::air:
      over(s.air_rgb[0] / 255, s.air_rgb[1] / 255, s.air_rgb[2] / 255,
           std::clamp(s.air, 0.0, 255.0) / 255 * k.content);
      break;
  }
  if (s.suit) over(0.25, 0.55, 0.20, 0.18 * k.suit);
  if (s.stealth) over(0.45, 0.45, 0.45, 0.25 * k.ring);
  if (s.shield) over(0.95, 0.80, 0.25, 0.22 * k.pent);
  if (s.power) over(0.20, 0.30, 0.95, 0.22 * k.quad);
  over(0.62, 0.42, 0.12, std::min(s.armour / 300.0, 0.3) * k.damage);
  over(0.75, 0.05, 0.02, std::min(s.hurt / 300.0, 0.45) * k.damage);
  over(215 / 255.0, 186 / 255.0, 69 / 255.0, std::clamp(s.bonus, 0.0, 255.0) / 255.0 * k.bonus);
  rgba[0] = c[0], rgba[1] = c[1], rgba[2] = c[2], rgba[3] = a;
}

void dust_off(const Dust& d, double from, double to, uint32_t seed, Particles* out) {
  if (!(from > to)) return;
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 1400; ++i) {
    // Every candidate draws the same numbers, kept or not, so a seed's points are the same
    // whatever the shares: the cut passing in two frames throws what it throws in one.
    const BodyPoint b = body_point(d, r);
    const double p[3] = {d.at[0] + b.off[0], d.at[1] + b.off[1], d.at[2] + b.off[2]};
    double dir[3];
    scatter(d, r, 0.9, -0.25, 0.8, dir);
    const double speed = rnd(r, 0.4, 4.5);
    double v[3];
    for (int k = 0; k < 3; ++k) v[k] = dir[k] * speed;
    Particle q = flake(p, v, rnd(r, 0.8, 2.8), r);
    q.drag = float(rnd(r, 0.15, 1.5));
    q.fall = float(rnd(r, -0.06, 0.08));            // some held up by the air, some sinking
    if (b.share < to || b.share >= from) continue;  // not crossed by the cut this frame
    out->push_back(q);
  }
}

Landing::Landing(double (*land)(double share)) : land_s(land) {
  for (size_t i = 0; i < even.size(); ++i) even[i] = land(double(i) / double(even.size() - 1));
}

void dust_in(const Dust& d, double was, double age, const Landing& land_at, uint32_t seed,
             Particles* out) {
  if (!(age > was)) return;
  Rng r = ge::core::make_rng(seed);
  const double side[3] = {d.facing[2], 0, -d.facing[0]};
  for (int i = 0; i < 1400; ++i) {
    BodyPoint b = body_point(d, r);
    if (d.keep_off_eye) {
      // Seen from inside the figure: the ash lands in the air ahead of the eyes, through the
      // whole arrival, and the eyes see it gather and go.
      const double far = rnd(r, 0.6, 1.4), across = rnd(r, -0.7, 0.7), up = rnd(r, -0.5, 0.3);
      for (int k = 0; k < 3; ++k)
        b.off[k] = d.eye[k] - d.at[k] + (d.facing[k] + side[k] * across + (k == 1 ? up : 0)) * far;
      b.share = rnd(r, 0, 0.95);
    }
    double dir[3];
    scatter(d, r, 0.9, -0.5, 0.5, dir);
    const double speed = rnd(r, 1.2, 3.5), flight = rnd(r, 0.1, 0.5);
    Rng look = r;  // the flake's own numbers, drawn whether it is born or not
    (void)rnd(r, 0, 1), (void)rnd(r, 0, 1), (void)rnd(r, 0, 1), (void)rnd(r, 0, 1);
    if (b.share >= 1) continue;
    // Between the landings of the even shares round it: out, when no time between them would do.
    const auto step = size_t(std::max(b.share, 0.0) * double(land_at.even.size() - 1));
    constexpr double kHair = 1e-6;
    const double soonest = land_at.even[step] - kHair, latest = land_at.even[step + 1] + kHair;
    if (soonest - flight >= age || latest - age < 0.02 ||
        (was >= 0 && std::max(latest - flight, 0.0) < was))
      continue;
    const double land = land_at.land_s(b.share);
    // It sets off `flight` s before it lands, or at once when that is before the warp began.
    const double off = std::max(land - flight, 0.0);
    if (off >= age || (off < was && was >= 0)) continue;
    const double life = land - age;
    if (life < 0.02) continue;
    double v[3], p[3], end[3];
    for (int k = 0; k < 3; ++k) {
      v[k] = dir[k] * speed;  // downwind: from upwind of the point to it
      end[k] = d.at[k] + b.off[k];
      p[k] = end[k] - v[k] * life;  // so it ends on the point
    }
    if (d.keep_off_eye) {
      // The nearest its line comes to the eye.
      double ab[3], ae[3], ab2 = 0, t = 0;
      for (int k = 0; k < 3; ++k) {
        ab[k] = end[k] - p[k];
        ae[k] = d.eye[k] - p[k];
        ab2 += ab[k] * ab[k];
        t += ab[k] * ae[k];
      }
      t = ab2 > 0 ? std::clamp(t / ab2, 0.0, 1.0) : 0;
      double n2 = 0;
      for (int k = 0; k < 3; ++k)
        n2 += (p[k] + ab[k] * t - d.eye[k]) * (p[k] + ab[k] * t - d.eye[k]);
      if (n2 < d.eye_clear * d.eye_clear) continue;
    }
    out->push_back(flake(p, v, life, look));
  }
}

}  // namespace shooters_edge::effects
