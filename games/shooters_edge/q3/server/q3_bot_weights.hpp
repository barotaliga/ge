// QUAKE III ARENA'S FUZZY WEIGHTS: the shared fuzzy weights (kits/gen3/bot_weights.hpp) under the
// names the game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's fuzzy weights: the shared ones under its names
// ge:keywords q3 fuzzy-weights weight-config inventory switch-case balance botfiles item-weights
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_weights.hpp"

namespace shooters_edge::server {

using Q3BotWeightCase = ge::gen3::BotWeightCase;
using Q3BotWeightSwitch = ge::gen3::BotWeightSwitch;
using Q3BotWeight = ge::gen3::BotWeight;
using Q3BotWeights = ge::gen3::BotWeights;
using Q3BotWeightBook = ge::gen3::BotWeightBook;

}  // namespace shooters_edge::server
