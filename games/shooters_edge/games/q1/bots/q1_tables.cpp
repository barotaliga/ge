// Quake's row of the bots' tables (bots/bot_table.hpp): its maps' book and its weapons' fire
// sounds, which other games' bots read where Quake's maps or weapons play.
//
// ge:summary Quake's row of the bots' tables: its maps' book and its fire sounds
// ge:keywords bot-table q1 module-row q1_bot_table map-book fire-sounds
// ge:skill bots shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/games/q1/bots/q1_maps.hpp"

namespace shooters_edge::bots {

extern const BotTable q1_bot_table;
const BotTable q1_bot_table{.id = "q1", .maps = &quake_maps, .fire_sounds = &first_fire_sounds};

}  // namespace shooters_edge::bots
