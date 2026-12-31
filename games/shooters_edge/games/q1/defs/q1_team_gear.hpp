// QUAKE'S ITEM BITS AS A TEAMMATE'S GEAR, for the team overlay (genres/shooter/team_overlay.hpp):
// the word a team reads a player's weapons by, his armour's class, his powerups' letters, and the
// rounds for the best weapon he carries. A server writes them into its team lines; a client reads
// them off the item bits of a server's line that has none. Header-only and plain.
//
// - **The word**: the rocket launcher and the lightning gun are what a team asks after, so both
//   are said in one word, "RLG"; one alone is "RL" or "LG"; without either, the best of the rest
//   by its short name (GL, SNG, SSG, NG, SG), and nothing for the axe alone.
// - **The rounds**: of the first weapon in that order: rockets, cells, rockets, nails, shells,
//   nails, shells; -1 for the axe.
// - **The powerups**: Q the quad, P the pentagram, R the ring.
//
// ge:summary Quake's item bits as the team overlay's gear: the weapons' word, armour class, rounds
// ge:keywords q1 team-gear q1_team_gear q1_team_ammo rlg best-weapon armour-class powerups
// ge:keywords team-overlay item-bits
// ge:skill classic shooter
// ge:test tests/shooters_edge_hud_overlays_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include <cstdint>
#include <string>

#include "shooter/team_overlay.hpp"

namespace ge::classic {

namespace q1_team_bits {
inline constexpr uint32_t kShotgun = 1, kSuperShotgun = 2, kNailgun = 4, kSuperNailgun = 8;
inline constexpr uint32_t kGrenadeLauncher = 16, kRocketLauncher = 32, kLightning = 64;
inline constexpr uint32_t kArmour1 = 8192, kArmour2 = 16384, kArmour3 = 32768;
inline constexpr uint32_t kRing = 524288, kPentagram = 1048576, kQuad = 4194304;
}  // namespace q1_team_bits

inline shooter::TeamGear q1_team_gear(uint32_t items) {
  using namespace q1_team_bits;
  const auto has = [&](uint32_t bit) { return (items & bit) != 0; };
  shooter::TeamGear g;
  if (has(kRocketLauncher)) g.weapons = has(kLightning) ? "RLG" : "RL";
  if (g.weapons.empty())
    g.weapons = has(kLightning)         ? "LG"
                : has(kGrenadeLauncher) ? "GL"
                : has(kSuperNailgun)    ? "SNG"
                : has(kSuperShotgun)    ? "SSG"
                : has(kNailgun)         ? "NG"
                : has(kShotgun)         ? "SG"
                                        : "";
  g.armour_class = has(kArmour3) ? 3 : has(kArmour2) ? 2 : has(kArmour1) ? 1 : 0;
  if (has(kQuad)) g.powers += 'Q';
  if (has(kPentagram)) g.powers += 'P';
  if (has(kRing)) g.powers += 'R';
  return g;
}

// The rounds for the best weapon in `items`, of `ammo` (shells, nails, rockets, cells); -1 when
// he carries none that takes any.
inline int q1_team_ammo(uint32_t items, const int ammo[4]) {
  using namespace q1_team_bits;
  const auto has = [&](uint32_t bit) { return (items & bit) != 0; };
  return has(kRocketLauncher)    ? ammo[2]
         : has(kLightning)       ? ammo[3]
         : has(kGrenadeLauncher) ? ammo[2]
         : has(kSuperNailgun)    ? ammo[1]
         : has(kSuperShotgun)    ? ammo[0]
         : has(kNailgun)         ? ammo[1]
         : has(kShotgun)         ? ammo[0]
                                 : -1;
}

}  // namespace ge::classic
