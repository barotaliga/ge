// A dead limp body shot apart: the damage it takes, its burst and its pieces' throws
// (corpse_burst.hpp).
//
// ge:summary A dead limp body shot apart: the damage, the burst speed and the pieces thrown
// ge:keywords corpse-burst corpse_burst blow_damage blast_damage_at burst_speed v_ragdoll_gibs
// ge:skill shooter
// ge:test tests/shooters_edge_corpse_burst_test.cpp
#include "shooters_edge/app/corpse_burst.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"

namespace shooters_edge::effects {

namespace {

namespace lm = ge::core::libm;
using Rng = ge::core::Rng;

double rnd(Rng& r, double lo, double hi) { return ge::core::range(r, lo, hi); }

double len3(const double v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// A way spread evenly over the sphere.
void any_way(Rng& r, double out[3]) {
  const double y = rnd(r, -1, 1);
  const double a = rnd(r, 0, ge::core::kTau);
  const double s = std::sqrt(std::max(0.0, 1 - y * y));
  out[0] = s * lm::cos(a);
  out[1] = y;
  out[2] = s * lm::sin(a);
}

void unit(double v[3], const double fallback[3]) {
  const double l = len3(v);
  for (int k = 0; k < 3; ++k) v[k] = l > 1e-9 ? v[k] / l : fallback[k];
}

}  // namespace

double blow_damage(BloodBy by, int count) {
  const double n = std::max(count, 1);
  switch (by) {
    case BloodBy::pellet:
      return kPelletDamage * n;
    case BloodBy::nail:
      return kNailDamage;
    case BloodBy::blade:
      return kBladeDamage;
    case BloodBy::arc:
      return kArcDamage;
    case BloodBy::blast:
      return kBlastDamage;
    case BloodBy::any:
    case BloodBy::drip:
      break;
  }
  return kPelletDamage * n;  // a hit nobody's: as a pellet's
}

double blast_damage_at(double dist_m) {
  return std::max(0.0, kBlastDamage - kBlastFalloffPerM * std::max(0.0, dist_m));
}

double burst_speed(double damage) {
  return std::clamp(kBurstMsPerDamage * damage, kBurstLeastMs, kBurstMostMs);
}

void corpse_burst(const CorpseBurst& b, uint32_t seed, std::vector<BurstPiece>& out) {
  out.clear();
  const size_t n = std::min(b.at.size(), b.vel.size()) / 3;
  if (n == 0) return;
  Rng r = ge::core::make_rng(seed * 2654435761u + 0xc0b5u);
  const double speed = burst_speed(b.damage);
  // The body's highest point: the head's.
  size_t top = 0;
  for (size_t i = 1; i < n; ++i)
    if (b.at[i * 3 + 1] > b.at[top * 3 + 1]) top = i;
  const int gibs = kBurstGibs + ge::core::int_in(r, 0, 2);
  const double up[3] = {0, 1, 0};
  for (int i = 0; i <= gibs; ++i) {
    BurstPiece p;
    p.head = i == gibs;
    // Each piece from its own part of the body, spread along its points.
    const size_t at =
        p.head ? top : (size_t(i) * n / size_t(gibs) + size_t(ge::core::int_in(r, 0, 1))) % n;
    p.variant = static_cast<uint8_t>(ge::core::int_in(r, 0, 2));
    p.scale = static_cast<float>(rnd(r, kBurstScaleLo, kBurstScaleHi));
    double way[3];
    if (b.blast) {
      for (int k = 0; k < 3; ++k) way[k] = b.at[at * 3 + size_t(k)] - b.centre[k];
      unit(way, up);
      way[1] += kBurstBlastLift;
      unit(way, up);
    } else {
      double any[3];
      any_way(r, any);
      for (int k = 0; k < 3; ++k) way[k] = b.dir[k] + kBurstCone * 2 * any[k];
      unit(way, b.dir);
    }
    double jitter[3];
    any_way(r, jitter);
    const double s = speed * rnd(r, 0.6, 1.4);
    for (int k = 0; k < 3; ++k) {
      p.at[k] = b.at[at * 3 + size_t(k)];
      p.vel[k] = b.vel[at * 3 + size_t(k)] + way[k] * s + jitter[k] * 0.25 * s;
    }
    double axis[3];
    any_way(r, axis);
    const double spin = rnd(r, 2, 6) + rnd(r, 0.5, 1.5) * s;
    for (int k = 0; k < 3; ++k) p.spin[k] = axis[k] * spin;
    out.push_back(p);
  }
}

}  // namespace shooters_edge::effects
