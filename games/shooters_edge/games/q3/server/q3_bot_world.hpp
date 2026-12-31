// QUAKE III ARENA'S BOT LIBRARY'S WORLD: the shared ones (kits/gen3/bot_world.hpp) under the names
// the game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bot library's world: the shared ones under its names
// ge:keywords q3 botlib bot-entities entity-update brush-models plat bobbing mover-origin
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_world.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_aas_move.hpp"

namespace shooters_edge::server {

namespace q3bsolid = ge::gen3::botsolid;
using Q3BotModelKind = ge::gen3::BotModelKind;
using Q3BotModel = ge::gen3::BotModel;
using Q3BotEntityState = ge::gen3::BotEntityState;
using Q3BotEntity = ge::gen3::BotEntity;
using Q3BotEntities = ge::gen3::BotEntities;
inline constexpr auto kQ3BotMoverKind = ge::gen3::kBotMoverKind;

}  // namespace shooters_edge::server
