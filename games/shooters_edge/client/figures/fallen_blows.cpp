// See fallen_blows.hpp.
//
// ge:summary Rounds, slugs and blasts turned into the blows a fallen body takes
// ge:keywords ragdoll body-blow round_blow blast_blow mark_slug_blows blow_damage
// ge:skill shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/client/figures/fallen_blows.hpp"

#include <algorithm>
#include <cmath>

#include "detail/vec.hpp"

namespace shooters_edge::client {

using ge::core::Vec3;
using ge::detail::add;
using ge::detail::dot;
using ge::detail::length;
using ge::detail::mul;
using ge::detail::sub;
using Kind = ge::ragdoll::Blow;

namespace {

constexpr double kRoundReachM = 1.0;  // a round's blow reaches a body this near where it struck
constexpr double kBlastReachM = 4.0;  // an explosion's push: a rocket's splash and a bit
constexpr double kBlastSpeed = 11.5;  // m/s at the blast's heart
constexpr double kSlugSpeed = 3.5;

}  // namespace

double blow_damage(effects::BloodBy by, int count) {
  using By = effects::BloodBy;
  switch (by) {
    case By::pellet:
      return kPelletDamage * std::max(count, 1);
    case By::blade:
      return kBladeDamage;
    case By::arc:
      return kArcDamage;
    case By::nail:
      return kNailDamage;
    case By::any:  // a hit nobody's: as a pellet's
      return kPelletDamage * std::max(count, 1);
    case By::blast:  // the explosion's own blow has the damage
    case By::drip:
      return 0;
  }
  return 0;
}

double blast_damage_at(double dist_m) {
  return std::max(0.0, kBlastDamage - kBlastFalloffPerM * std::max(0.0, dist_m));
}

BodyBlow round_blow(effects::BloodBy by, int count, const double at[3], const double dir[3],
                    double t) {
  BodyBlow b;
  for (int k = 0; k < 3; k++) {
    b.at[k] = at[k];
    b.dir[k] = dir[k];
  }
  b.t = t;
  b.reach = kRoundReachM;
  b.damage = blow_damage(by, count);
  const int n = std::max(count, 1);
  using By = effects::BloodBy;
  switch (by) {
    case By::pellet:
      b.kind = Kind::shot;
      b.speed = std::min(3.0, 0.5 * n);
      b.harm = std::min(0.35, 0.03 * n);
      break;
    case By::nail:
      b.speed = 1.1;
      b.harm = 0.04;
      break;
    case By::blade:
      b.kind = Kind::blade;
      b.speed = 2.0;
      b.harm = 0.4;
      break;
    case By::arc:
      b.kind = Kind::beam;
      b.speed = 0.5;
      b.harm = 0.05;
      break;
    case By::blast:
      b.kind = Kind::shot;
      b.speed = 2.0;
      b.harm = 0.1;
      break;
    case By::drip:
      break;
    case By::any:
      b.speed = 1.75;
      b.harm = 0.05;
      break;
  }
  return b;
}

BodyBlow blast_blow(const double at[3], double t) {
  BodyBlow b;
  b.kind = Kind::blast;
  for (int k = 0; k < 3; k++) b.at[k] = at[k];
  b.t = t;
  b.speed = kBlastSpeed;
  b.reach = kBlastReachM;
  b.harm = 0.2;
  b.damage = kBlastDamage;
  return b;
}

void mark_slug_blows(std::span<BodyBlow> blows, std::span<const SlugLine> slugs) {
  for (BodyBlow& b : blows) {
    if (b.kind == Kind::blast || b.kind == Kind::beam) continue;
    const Vec3 at{b.at[0], b.at[1], b.at[2]};
    for (const SlugLine& g : slugs) {
      if (std::abs(g.t - b.t) > kSlugSameS) continue;
      const Vec3 from{g.from[0], g.from[1], g.from[2]};
      const Vec3 way = sub(Vec3{g.to[0], g.to[1], g.to[2]}, from);
      const double len = length(way);
      if (len < 1e-6) continue;
      const Vec3 dir = mul(way, 1 / len);
      const double along = std::clamp(dot(sub(at, from), dir), 0.0, len);
      if (length(sub(at, add(from, mul(dir, along)))) > kSlugReachM) continue;
      b.kind = Kind::beam;
      b.dir[0] = dir.x, b.dir[1] = dir.y, b.dir[2] = dir.z;
      b.speed = std::max(b.speed, kSlugSpeed);
      b.harm = std::max(b.harm, 0.5);
      b.damage = std::max(b.damage, kSlugDamage);
      break;
    }
  }
}

}  // namespace shooters_edge::client
