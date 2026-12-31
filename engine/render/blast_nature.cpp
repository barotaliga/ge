// A blast's nature dealt off its seed, and put on its look.
//
// ge:summary Blast nature definitions: the draws, how charge and burn carry the rest, the seed
// ge:keywords render explosion blast nature_of apply_nature blast_seed variation
// ge:skill render
// ge:test tests/render_blast_room_test.cpp
#include "render/blast_nature.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "render/explosion.hpp"

namespace ge::render {

namespace {

namespace lm = ge::core::libm;
constexpr uint32_t kNatureSalt = 0x51ed270bu;  // its own stream: births and scorch keep theirs

// 1 at 0, up by about e^x and down by as much: a factor and its inverse are as likely.
double by(double x) { return x >= 0 ? 1 + x + 0.5 * x * x : 1 / (1 - x + 0.5 * x * x); }

}  // namespace

BlastNature nature_of(uint32_t seed, double vary) {
  BlastNature n;
  const double much = std::clamp(vary, 0.0, 1.0);
  if (much == 0) return n;
  // Seeds that count up must not deal neighbours alike.
  core::Rng rng = core::make_rng((seed ^ kNatureSalt) * 0x9e3779b1u);
  const auto u = [&] { return much * (2 * core::next(rng) - 1); };
  const double charge = u(), dirty = u();
  n.size = 1 + 0.15 * charge;
  n.grow = by(-0.2 * charge + 0.15 * u());
  n.smoke_grow = 1 + 0.35 * u();
  n.rise = by(0.25 * u());
  n.fire = 1 - 0.15 * std::max(dirty, 0.0);
  n.burn = by(0.12 * charge - 0.06 * dirty + 0.12 * u());
  n.heat_k = 110 * charge - 130 * dirty;
  n.cool_k = -70 * dirty + 50 * u();
  n.flash = 1 + 0.25 * charge;
  n.flash_long = by(0.45 * u());
  n.smoke = by(0.4 * dirty + 0.2 * u());
  n.smoke_build = by(-0.3 * dirty + 0.15 * u());
  n.smoke_long = by(0.15 * dirty + 0.15 * u());
  n.albedo = by(-0.55 * dirty + 0.2 * u());
  n.warm = u();
  n.billows = 1 + 0.3 * u();
  n.billow_size = by(0.28 * u());
  n.fray = 1 + 0.4 * u();
  n.roll = by(0.5 * u());
  n.sparks = std::min(by(0.4 * charge + 0.3 * u()), kMostThrown);
  n.spark_speed = 1 + 0.15 * charge + 0.1 * u();
  n.debris = std::min(by(0.45 * u()), kMostThrown);
  // Most hardly blow at all; a few are carried off.
  const double way = 2 * 3.14159265358979323846 * core::next(rng), blow = u();
  n.drift[0] = 0.4 * blow * blow * lm::cos(way);
  n.drift[1] = 0.4 * blow * blow * lm::sin(way);
  for (double& l : n.lean) l = 1 + 0.2 * u();
  for (double& h : n.hot) h = 0.3 * u();
  double q2 = 0;
  for (int k = 0; k < 3; ++k) {
    n.turn[k] = u();
    q2 += n.turn[k] * n.turn[k];
  }
  n.turn[3] = 0.6;
  const double l = std::sqrt(q2 + n.turn[3] * n.turn[3]);
  for (double& t : n.turn) t /= l;
  const double a[3] = {u(), 0.5 * much, u()};
  const double al = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  for (int k = 0; k < 3; ++k) n.spin_axis[k] = a[k] / al;
  n.spin = 0.45 * u();
  return n;
}

BlastLook apply_nature(const BlastLook& look, const BlastNature& n) {
  BlastLook k = look;
  k.radius_m *= n.size;
  k.grow_s *= n.grow;
  k.smoke_grow *= n.smoke_grow;
  k.rise *= n.rise;
  k.fire *= n.fire;
  k.fire_s *= n.burn;
  k.cool_s *= n.burn;
  k.core_k = std::clamp(k.core_k + n.heat_k, 900.0, 3200.0);
  k.cool_k = std::clamp(k.cool_k + n.cool_k, 700.0, k.core_k);
  k.flash = std::min(k.flash * n.flash, 1.0);
  k.smoke = std::min(k.smoke * n.smoke, 2.0);
  k.smoke_in_s *= n.smoke_build;
  k.smoke_s *= n.smoke_long;
  k.smoke_albedo = std::min(k.smoke_albedo * n.albedo, 0.98);
  k.smoke_tint[0] *= static_cast<float>(1 + 0.08 * n.warm);
  k.smoke_tint[2] *= static_cast<float>(1 - 0.16 * n.warm);
  k.billows *= n.billows;
  k.billow_size *= n.billow_size;
  k.fray *= n.fray;
  k.roll *= n.roll;
  k.sparks = static_cast<uint32_t>(std::lround(k.sparks * n.sparks));
  k.spark_speed *= n.spark_speed;
  k.debris = static_cast<uint32_t>(std::lround(k.debris * n.debris));
  return k;
}

void made_of_the_same(BlastNature& n, const BlastNature& whole) {
  n.fire = whole.fire;
  n.heat_k = whole.heat_k;
  n.cool_k = whole.cool_k;
  n.smoke = 0.7 * whole.smoke;  // it lies in the other's smoke: thinner, or its rim shows
  n.smoke_build = whole.smoke_build;
  n.albedo = 0.92 * whole.albedo;  // small, it shades itself less than what it lies in
  n.warm = whole.warm;
  n.drift[0] = whole.drift[0];
  n.drift[1] = whole.drift[1];
}

uint32_t blast_seed(std::span<const int32_t> sent) {
  uint32_t h = 0x811c9dc5u;
  for (const int32_t v : sent) {
    h = (h ^ static_cast<uint32_t>(v)) * 0x01000193u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
  }
  return h;
}

}  // namespace ge::render
