// QUAKE III ARENA'S BOTS MOVING ALONG THEIR WAYS: the shared ones (kits/gen3/bot_move.hpp) under
// the names the game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bots moving along their ways: the shared ones under its names
// ge:keywords q3 bot-move move-to-goal travel-types elevator func-bob rocket-jump avoid-spots
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_move.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_aas_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/games/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/games/q3/server/q3_bot_world.hpp"

namespace shooters_edge::server {

namespace q3mfl = ge::gen3::botmfl;
namespace q3mr = ge::gen3::botmr;
namespace q3mv = ge::gen3::botmv;
using Q3BotLib = ge::gen3::BotLib;
using Q3BotAvoidSpot = ge::gen3::BotAvoidSpot;
using Q3BotGoal = ge::gen3::BotGoal;
using Q3BotMoveState = ge::gen3::BotMoveState;
using Q3BotMoveInit = ge::gen3::BotMoveInit;
using Q3BotMoveResult = ge::gen3::BotMoveResult;
inline constexpr auto kQ3AvoidClear = ge::gen3::kAvoidClear;
inline constexpr auto kQ3AvoidAlways = ge::gen3::kAvoidAlways;
inline constexpr auto kQ3AvoidDontBlock = ge::gen3::kAvoidDontBlock;

}  // namespace shooters_edge::server
