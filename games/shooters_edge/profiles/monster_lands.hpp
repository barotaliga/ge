// HOW MUCH OF A MONSTER'S DAMAGE REACHES THE PLAYER: the share of its might
// (classic/monster_might.hpp, which counts every shot as a hit and every moment as an attack) that
// it takes off a player who fights back, for each second it is after him in plain sight. A
// soldier's gun hits whoever it points at, a slow bolt or a grenade is stepped out of, and one
// monster waits longer between two attacks than another: without it a guest with a gun in place of
// one with slow bolts is two to ten times as hard.
//
// MEASURED, by labs `campaign-play`: its table "what each sort of monster took off him" gives the
// points a second, over the might it is played with (times its `match_harm` when it is a guest).
// Each number is the one of every level of both campaigns at skill 1 and of the levels it was a
// guest in, all together; to two figures, since the same monster comes out up to twice as good in
// one game's halls as in the other's. Measure a new game's the same way.
//
// BLOWS ARE NOT MEASURED: whether one lands is the player's doing, so those who only run up and
// strike, and whoever is not named here, have the usual share.
//
// ge:summary The share of each monster's damage that reaches the player, for remixed monsters
// ge:keywords monster-might cr_monsters_match monster-balance landing hit-rate accuracy remix
// ge:keywords monster_lands measured campaign-play
// ge:skill classic shooter
// ge:test tests/shooters_edge_monster_might_test.cpp
#pragma once

#include <algorithm>
#include <string_view>

#include "shooters_edge/classic/monster_might.hpp"

namespace shooters_edge::profiles {

struct MonsterLands {
  std::string_view name;  // its class name, or its lender's word for it
  float share = 0;
};
inline constexpr float kLandsUsually = 0.12f;
inline constexpr MonsterLands kMonsterLands[] = {
    // Quake's
    {"monster_army", 0.16f},
    {"monster_enforcer", 0.15f},
    {"monster_ogre", 0.13f},
    {"monster_ogre_marksman", 0.13f},
    {"monster_wizard", 0.10f},
    {"monster_zombie", 0.24f},
    {"monster_hell_knight", 0.20f},
    {"monster_shalrath", 0.35f},
    {"monster_shambler", 0.40f},
    {"monster_tarbaby", 0.60f},
    // Quake II's
    {"monster_soldier_light", 0.06f},
    {"monster_soldier", 0.065f},
    {"monster_infantry", 0.14f},
    {"monster_gunner", 0.055f},
    {"monster_gladiator", 0.08f},
    {"monster_flyer", 0.14f},
    {"monster_hover", 0.20f},
    {"monster_floater", 0.30f},
    {"monster_parasite", 0.08f},
    {"monster_chick", 0.16f},
    {"monster_tank", 0.16f},
    {"monster_tank_commander", 0.16f},
    // Return to Castle Wolfenstein's, by the names its module lends them under
    {"ai_soldier", 0.15f},
    {"ai_sniper", 0.67f},
    {"ai_venom", 0.39f},
    {"ai_blackguard", 0.29f},
    {"ai_zombie", 0.08f},
    {"ai_protosoldier", 0.60f},
    {"ai_supersoldier", 0.20f},
};

constexpr float monster_lands(std::string_view name) {
  for (const MonsterLands& m : kMonsterLands)
    if (m.name == name) return m.share;
  return kLandsUsually;
}

// A guest's hit is never worth more than this many of its own: past it one rocket of a monster
// that fires seldom would have to kill at once to keep up with one that never stops.
inline constexpr float kHardestMatch = 2;

// `own` standing in `replaced`'s place at `skill`: its health (of one that is whole again after
// every hit, what it is given back in all before it stays down), and its hits worth what brings the
// damage that reaches the player to that one's.
constexpr ge::classic::MonsterMatch match_guest(const ge::classic::MonsterMight& own,
                                                const ge::classic::MonsterMight& replaced,
                                                size_t skill) {
  ge::classic::MonsterMatch m = ge::classic::match_might(own, replaced, skill);
  if (own.mends) m.health = replaced.health[std::min<size_t>(skill, 3)];
  if (own.harm > 0 && replaced.harm > 0)
    m.harm =
        std::min(m.harm * monster_lands(replaced.name) / monster_lands(own.name), kHardestMatch);
  return m;
}

}  // namespace shooters_edge::profiles
