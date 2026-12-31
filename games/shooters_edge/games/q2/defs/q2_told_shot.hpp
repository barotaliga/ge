// WHAT QUAKE II DRAWS FOR ANOTHER GAME'S SHOT (classic/told_shot.hpp) where nothing draws that
// game's own look: a viewer another program runs, a recording, the plainest look. Its own
// temporary entity nearest to what the shot did, by the shot's weapon.
//
// ge:summary The Quake II effect that stands in for another game's told shot, by what it met
// ge:keywords q2_told_te told_shot te_gunshot te_shotgun te_blood explosion fallback remix
// ge:skill classic
// ge:test tests/shooters_edge_told_shot_test.cpp
#pragma once

#include "shooters_edge/classic/told_shot.hpp"

namespace ge::classic {

// Null: not a told shot. The numbers are Quake III Arena's (its shotgun 3, grenade 4, big gun 9),
// the only game that tells its shots so far; any other weapon takes the general effect.
constexpr const char* q2_told_te(const ToldShot& shot) {
  const bool arena = shot.game == "q3";
  switch (shot.end) {
    case ShotEnd::wall:
      return arena && shot.weapon == 3 ? "te_shotgun" : "te_gunshot";
    case ShotEnd::flesh:
      return "te_blood";
    case ShotEnd::spark:
      return "te_plasma_explosion";
    case ShotEnd::burst:
      return arena && shot.weapon == 4   ? "te_grenade_explosion"
             : arena && shot.weapon == 9 ? "te_bfg_explosion"
                                         : "te_rocket_explosion";
    case ShotEnd::none:
      break;
  }
  return nullptr;
}

}  // namespace ge::classic
