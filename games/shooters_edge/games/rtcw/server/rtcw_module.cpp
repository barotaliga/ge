// Return to Castle Wolfenstein's row of the game module table (server/game_module.hpp): today what
// it lends the other classic games under classic remix (rtcw_lent.hpp). Its own levels and matches
// are served by its own server (rtcw/net), so no map of the shared server is its to take, and it
// makes that server no rules.
//
// ge:summary Return to Castle Wolfenstein's row of the game module table: what it lends the others
// ge:keywords game-module rtcw module-row lends_things cr_items rtcw_game_module
// ge:skill shooter classic
// ge:test tests/rtcw_lent_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_lent.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

namespace {

bool takes_map(const MapSpec& /*map*/) { return false; }

RulesRunner make_rules(const ModuleRules& /*opt*/) { return {}; }

}  // namespace

extern const GameModule rtcw_game_module;
const GameModule rtcw_game_module{
    .id = "rtcw",
    .name = "Return to Castle Wolfenstein",
    .takes_map = &takes_map,
    .make_rules = &make_rules,
    .lends_things = &rtcw_lent(),
    .lends_monsters = &rtcw_lent_monsters(),
};

}  // namespace shooters_edge::server
