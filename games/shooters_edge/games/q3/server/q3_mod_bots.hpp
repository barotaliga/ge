// QUAKE III ARENA'S BOT LIBRARY AS A HOSTED GAME MODULE CALLS IT: the shared library's module face
// (kits/gen3/mod_bots.hpp) under the names the game's hosts use. A Quake III Arena module numbers
// its library calls as the library does (200 to 599), so the host hands them over as they come
// (q3_mod_host.cpp). The game lends its blast gear for bot maps built at a match's start.
//
// ge:summary Quake III Arena's bot library for a hosted game module: the shared one under its names
// ge:keywords q3 botlib bot-library hosted-module qagame trap-calls q3_mod_bots_call
// ge:skill bots quakec gen3
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#pragma once

#include <cstdint>

#include "gen3/mod_bots.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_bot_character.hpp"
#include "shooters_edge/games/q3/server/q3_bot_chat.hpp"
#include "shooters_edge/games/q3/server/q3_bot_goals.hpp"
#include "shooters_edge/games/q3/server/q3_bot_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_weapons.hpp"
#include "shooters_edge/games/q3/server/q3_bot_weights.hpp"
#include "shooters_edge/games/q3/server/q3_botmap.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kQ3BotSlots = ge::gen3::kBotSlots;
using Q3ModBots = ge::gen3::ModBots;

}  // namespace shooters_edge::server
