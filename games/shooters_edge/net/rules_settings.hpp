// THE RULES' OWN SETTINGS ON A SERVER'S CONSOLE: what a game's rules bind for themselves (Quake
// II's `sv_airaccelerate`, Quake III Arena's `g_speed` and `timelimit`) or its server beside them
// (`sv_pure`) declared to the server core
// beside the settings the game's server lists by hand, so its console describes them, lists them
// and completes them like any other, and `sesv` never calls one a stranger.
//
// - Each keeps an empty value until somebody sets it: empty is the rules' own default, which a mod
//   or a mission pack may have changed, and the core hands the game only what was set.
// - Left out: a name the core or the game's list already has, under either spelling, and a setting
//   only the rules themselves write.
//
// ge:summary The rules' own settings declared to the server core, beside the game's listed ones
// ge:keywords rules-settings game-rule sesv server-console g_speed timelimit sv_airaccelerate
// ge:skill console shooter
// ge:test tests/shooters_edge_rules_settings_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "server/server.hpp"

namespace shooters_edge::net {

// The settings `game`'s rules and server bind ("q2", "q3") that `listed` (its server, its rules and
// names filled in) does not have. Their text lives as long as the program; read once a game's
// server.
std::vector<ge::server::GameRule> rules_own_settings(std::string_view game,
                                                     const ge::server::ServerGame& listed);

}  // namespace shooters_edge::net
