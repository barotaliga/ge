// QUAKE III ARENA'S BOT GOALS: the shared ones (kits/gen3/bot_goals.hpp) under the names the game's
// bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bot goals: the shared ones under its names
// ge:keywords q3 bot-goals level-items item-config items-c goal-stack avoid-goals camp-spots
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_goals.hpp"
#include "shooters_edge/games/q3/server/q3_bot_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_weights.hpp"

namespace shooters_edge::server {

namespace q3gfl = ge::gen3::botgfl;
namespace q3ifl = ge::gen3::botifl;
using Q3BotItemKind = ge::gen3::BotItemKind;
using Q3BotLevelItem = ge::gen3::BotLevelItem;
using Q3BotSpot = ge::gen3::BotSpot;
using Q3BotItems = ge::gen3::BotItems;
using Q3BotGoalState = ge::gen3::BotGoalState;
inline constexpr auto kQ3BotSingleGame = ge::gen3::kBotSingleGame;
inline constexpr auto kQ3BotTeamGames = ge::gen3::kBotTeamGames;
inline constexpr auto kQ3BotGoalStack = ge::gen3::kBotGoalStack;
inline constexpr auto kQ3BotAvoidGoals = ge::gen3::kBotAvoidGoals;

}  // namespace shooters_edge::server
