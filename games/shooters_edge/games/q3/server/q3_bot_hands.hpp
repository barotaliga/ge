// QUAKE III ARENA'S BOTS' HANDS: the shared ones (kits/gen3/bot_hands.hpp) under the names the
// game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bots' hands: the shared ones under its names
// ge:keywords q3 bot-input elementary-actions bot-hands action-bits jump-once bot-command
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_hands.hpp"

namespace shooters_edge::server {

namespace q3act = ge::gen3::botact;
using Q3BotHands = ge::gen3::BotHands;
inline constexpr auto kQ3BotMostSpeed = ge::gen3::kBotMostSpeed;

}  // namespace shooters_edge::server
