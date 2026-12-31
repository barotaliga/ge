// The powers a Quake III Arena player's entity names, as the pictures of powers know them
// (classic/power_looks.hpp's worn-power): its `powerups` word, a bit a power.
//
// ge:summary A Quake III Arena entity's powerups word read as the powers its carrier wears
// ge:keywords q3 powerup q3_worn carrier quad battle-suit haste regen flight persistant
// ge:keywords r_powerups
// ge:skill classic shooter
// ge:test tests/shooters_edge_power_looks_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>

#include "shooters_edge/classic/power_looks.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace ge::classic {

// `red`: he plays for the red team, whose quad is red.
constexpr uint32_t q3_worn(int32_t powerups, bool red) {
  struct Pair {
    int32_t theirs;
    uint32_t worn;
  };
  constexpr Pair kPairs[] = {
      {kQ3PowerBattleSuit, kWornSuit},   {kQ3PowerHaste, kWornHaste},
      {kQ3PowerRegeneration, kWornMend}, {kQ3PowerFlight, kWornFlight},
      {kQ3PowerInvisibility, kWornVeil}, {kQ3PowerScout, kWornScout},
      {kQ3PowerGuard, kWornGuard},       {kQ3PowerDoubler, kWornDouble},
      {kQ3PowerAmmoRegen, kWornFeed},    {kQ3PowerInvulnerability, kWornWard}};
  uint32_t worn = 0;
  if ((powerups & 1 << kQ3PowerQuad) != 0) worn |= red ? kWornAnger : kWornDamage;
  for (const Pair& p : kPairs)
    if ((powerups & 1 << p.theirs) != 0) worn |= p.worn;
  return worn;
}

}  // namespace ge::classic
