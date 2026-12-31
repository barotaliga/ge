// QUAKE III ARENA'S BOT MAP BUILDER: the shared builder (kits/gen3/botmap.hpp, botmap_space.hpp,
// botmap_areas.hpp, botmap_ways.hpp, botmap_movers.hpp, botmap_clusters.hpp) under the names the
// game's bots use, and the one thing the game hands it: the blast gear (which of its items are
// worth a blast jump, and its rocket's reach). The calls are the kit's own
// (`ge::gen3::botmap_for`, `ge::gen3::botmap_build` ...).
//
// ge:summary Quake III Arena's bot map builder: the shared builder under its names, its blast gear
// ge:keywords q3 bot-map aas-build botmap blast-gear rocket-jump q3_bot_blast_gear
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <cstdint>

#include "gen3/botmap.hpp"
#include "gen3/botmap_areas.hpp"
#include "gen3/botmap_clusters.hpp"
#include "gen3/botmap_movers.hpp"
#include "gen3/botmap_space.hpp"
#include "gen3/botmap_ways.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_aas_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_settings.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kQ3BotMapRecipe = ge::gen3::kBotMapRecipe;
using Q3BotMapFiles = ge::gen3::BotMapFiles;
using Q3BotMapFrom = ge::gen3::BotMapFrom;
using Q3BotSpace = ge::gen3::BotSpace;
using Q3BotBox = ge::gen3::BotBox;
using Q3BotAreas = ge::gen3::BotAreas;
using Q3BotClusters = ge::gen3::BotClusters;
using Q3BotWays = ge::gen3::BotWays;
using Q3BotWayMade = ge::gen3::BotWayMade;
using Q3BotMoverAsk = ge::gen3::BotMoverAsk;
using Q3BotBlastGear = ge::gen3::BlastGear;

// The game's blast gear: its map items by their parts (the heavy weapons, the big armour and
// health, the powers) are worth a blast jump, and the rocket's splash reach lifts it.
Q3BotBlastGear q3_bot_blast_gear();

}  // namespace shooters_edge::server
