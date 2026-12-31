// HOW QUAKE'S BODIES COME APART, AS ANY RULES THROW THEM: which health tears a monster apart, the
// pieces, their speed from the health it died on, their spin, and the head the body becomes.
// Header-only, so Quake's campaign (games/q1/server/rules_campaign_ai.cpp), its deathmatch
// (games/q1/server/rules_common_quake.cpp) and Quake II's server running Quake's monsters
// (games/q2/server/q2_quake_monsters.cpp) throw alike. What a kind leaves is its roster row's
// (q1_monster_kinds.hpp: `gib`, `head`, `gibs`, `gib_first`, `gib_noise`, `death_solid`).
//
// `roll()` draws a float in [0, 1).
//
// ge:summary Quake's gibs: when a monster is torn apart, the pieces, their speed, spin and head
// ge:keywords q1 gibs gib pieces head throw torn-apart udeath corpse cr_monsters remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_q1_monster_attacks_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include <string_view>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"

namespace ge::classic::q1_gibs {

inline constexpr std::string_view kPieces[3] = {"progs/gib1.mdl", "progs/gib2.mdl",
                                                "progs/gib3.mdl"};
inline constexpr std::string_view kTornApart = "player/udeath.wav";
inline constexpr float kHeadDrop = 24;      // the head starts this far under the body's origin
inline constexpr float kLeastHealth = -99;  // a monster's death is told no lower: ×2 at most

// Piece `n` (0 to 2) of a monster of `k`'s.
constexpr std::string_view piece_of(const Q1MonsterKind& k, int n) {
  return k.gibs.empty() ? kPieces[n] : k.gibs;
}

// A monster of `k` killed down to `health`: thrown apart rather than left lying (a zombie always).
constexpr bool torn(const Q1MonsterKind& k, float health) {
  return k.gib > kQ1NeverGibbed && (health < k.gib || k.gib >= 0);
}

// A piece's speed from the health its body died on: up to 100 each way across and 200 to 300 up,
// times 0.7 above -50, 2 down to -200, 10 below.
template <class Roll>
ge::shooter::Vec3f speed_of(float health, Roll&& roll) {
  const float x = (2 * roll() - 1) * 100;
  const float y = (2 * roll() - 1) * 100;
  const float z = 200 + roll() * 100;
  const float harder = health > -50 ? 0.7f : health > -200 ? 2.0f : 10.0f;
  return {x * harder, y * harder, z * harder};
}

// A piece's spin, and a head's (about its height, either way), degrees a second.
template <class Roll>
ge::shooter::Vec3f spin_of(Roll&& roll) {
  const float x = roll() * 600;
  const float y = roll() * 600;
  const float z = roll() * 600;
  return {x, y, z};
}
template <class Roll>
ge::shooter::Vec3f head_spin(Roll&& roll) {
  return {0, (2 * roll() - 1) * 600, 0};
}

}  // namespace ge::classic::q1_gibs
