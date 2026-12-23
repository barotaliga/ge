// WHAT STRIKES THE DEAD (v_ragdoll, fallen.hpp): every round that drew blood and every explosion of
// the last second, as the effects keep them (world_fx.hpp), with the push it gives a body (m/s, a
// whole one), what it does to the joints near it and the game's own damage it is worth. A body
// takes those near it when it falls and each new one after that, so a corpse shot again moves, and
// once it has taken kBurstDamage since its death it comes apart.
//
// ge:summary The blows a fallen body takes: rounds, slugs and blasts, their push, harm and damage
// ge:keywords ragdoll blow body-blow round_blow blast_blow slug mark_slug_blows knockback damage
// ge:keywords blow_damage blast_damage_at kBurstDamage v_ragdoll
// ge:skill shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "ragdoll/corpse.hpp"
#include "shooters_edge/app/weapon_fx.hpp"

namespace shooters_edge::client {

// A blow the world took: a round into a body or an explosion, world m.
struct BodyBlow {
  ge::ragdoll::Blow::Kind kind = ge::ragdoll::Blow::round;
  double at[3] = {0, 0, 0};
  double dir[3] = {0, 0, 0};  // unit, the round's way; a blast's: none (pushes away from `at`)
  double speed = 0;           // m/s it gives a whole body it strikes full on
  double reach = 0;           // m: a body further than this from `at` takes none
  double harm = 0;            // what it does to the joints by it, 0..1
  double t = 0;               // when, the effects' clock
  // The game's raw damage it does: a round's own, a blast's at its heart (less further out),
  // whatever the body's health.
  double damage = 0;
  bool blast() const { return kind == ge::ragdoll::Blow::blast; }
};
inline constexpr double kBlowKeepS = 1;  // how long the effects keep a blow

inline constexpr double kBurstDamage = 40;  // a dead body comes apart once it has taken this
inline constexpr double kPelletDamage = 4, kNailDamage = 9, kBladeDamage = 20, kArcDamage = 30;
inline constexpr double kBlastDamage = 120;      // at a blast's heart
inline constexpr double kBlastFalloffPerM = 20;  // and this much less a metre out
// A round's raw damage by its kind and the message's count (a shotgun's pellets).
double blow_damage(effects::BloodBy by, int count);
// A blast's damage `dist_m` from its heart.
double blast_damage_at(double dist_m);

// The blow a round of kind `by` (`count` pellets or drops) gives, at `at` along `dir` (world). A
// drip is none (`speed` 0).
BodyBlow round_blow(effects::BloodBy by, int count, const double at[3], const double dir[3],
                    double t);
// An explosion's blow at `at` (world m).
BodyBlow blast_blow(const double at[3], double t);

// A slug gun's line (Quake II's rail), world m, and when it was fired: the round's blow on its
// line is the slug's (`mark_slug_blows`).
struct SlugLine {
  double from[3] = {0, 0, 0}, to[3] = {0, 0, 0};
  double t = 0;
};
inline constexpr double kSlugReachM = 0.4;  // a blow this near a slug's line was its
inline constexpr double kSlugSameS = 0.15;  // and struck this near the time it was fired
inline constexpr double kSlugDamage = 100;  // a slug's least damage (a match's rail)
// Each round's blow in `blows` that lies on one of `slugs` turned a beam's along it, its damage the
// slug's at least.
void mark_slug_blows(std::span<BodyBlow> blows, std::span<const SlugLine> slugs);

}  // namespace shooters_edge::client
