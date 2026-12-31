// QUAKE III ARENA'S BOT WEAPONS: the shared ones (kits/gen3/bot_weapons.hpp) under the names the
// game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bot weapons: the shared ones under its names
// ge:keywords q3 bot-weapons weapon-config weapons-c weaponinfo projectileinfo best-fight-weapon
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_weapons.hpp"
#include "shooters_edge/games/q3/server/q3_bot_weights.hpp"

namespace shooters_edge::server {

using Q3BotProjectile = ge::gen3::BotProjectile;
using Q3BotWeapon = ge::gen3::BotWeapon;
using Q3BotWeaponList = ge::gen3::BotWeaponList;
using Q3BotWeaponState = ge::gen3::BotWeaponState;
inline constexpr auto kQ3BotSplashes = ge::gen3::kBotSplashes;

}  // namespace shooters_edge::server
