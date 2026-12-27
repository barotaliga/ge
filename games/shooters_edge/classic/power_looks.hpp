// THE CLASSIC GAMES' POWERS TOLD BY WHAT THEY DO (r_powerups): every power of every game named by
// its kind and colours (shooter/powers.hpp), so one drawing (shooter/app/power_skins.hpp) serves
// them all and a power lent to another game in a remix keeps its look there.
//
// - AN ITEM is known by its model's file (`item_power`): a game adds a row, never code.
// - A CARRIER by what its entity says it wears (`Worn` bits), which each game's own reader fills
//   from its own effect bits (q1_worn, q2_worn, q3_worn): only what that game told every client
//   already, so nobody is given away by it.
//
// ge:summary Each classic game's powers by kind and colour: items by model file, carriers by bits
// ge:keywords powerup item_power worn_power worn-power power-looks r_powerups quad pentagram ring
// ge:keywords biosuit battle-suit haste regeneration flight techs runes double-damage power-screen
// ge:skill classic shooter
// ge:test tests/shooters_edge_power_looks_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooter/powers.hpp"

namespace ge::classic {

// What a carrier wears, a bit each. The order is the order they are drawn in.
enum WornPower : uint16_t {
  kWornDamage = 1u << 0,  // three or four times the harm
  kWornDouble = 1u << 1,  // twice the harm
  kWornWard = 1u << 2,    // no harm at all
  kWornSuit = 1u << 3,    // the battle suit
  kWornHaste = 1u << 4,
  kWornMend = 1u << 5,
  kWornFlight = 1u << 6,
  kWornVeil = 1u << 7,      // unseen
  kWornGuard = 1u << 8,     // half the harm, or a screen that takes it
  kWornScout = 1u << 9,     // Team Arena's quick feet
  kWornFeed = 1u << 10,     // and its quick hands
  kWornAnger = 1u << 11,    // damage worn by a red team's man
  kWornPact = 1u << 12,     // no harm at all, by Quake's pentagram
  kWornStamina = 1u << 13,  // runs without tiring
};
inline constexpr int kWornPowers = 14;

// The power the bit `which` (one of WornPower) stands for.
const ge::shooter::PowerTint& worn_power(uint32_t which);
// The power lying where a model of this file (as the game's files name it) lies; null: no power.
const ge::shooter::PowerTint* item_power(std::string_view model);

// Quake's effect bits: the blue and the red light QuakeWorld gives who has the quad and the
// pentagram.
uint32_t q1_worn(uint32_t effects);

}  // namespace ge::classic
