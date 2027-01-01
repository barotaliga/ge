// WHAT THE PLAYER'S CLI KNOWS OF THE PROGRAMS BESIDE THE GAME (`--side=server|tv|proxy|forward`):
//
// - a server's settings with the values its rules really start from. `ServerGame::rules` leaves a
//   rule's default empty ("unset leaves the game's own"), so `timelimit` would be told as nothing;
//   the rules made with no map (server/rules_manual.hpp), or the row's own words, say it is 0. Only
//   the CLI reads this table: a server still gets an empty word for what nobody set.
// - the hops' flags (net/hops_flags.hpp), which are all the settings those programs have.
//
// ge:summary secli's servers' settings with their real defaults, and the TV's, proxy's, forward's
// ge:keywords gamecli side server-defaults rule-defaults told_server_game side_programs hops
// ge:skill agent-interface console
// ge:test tests/shooters_edge_settings_report_test.cpp
#pragma once

#include <vector>

#include "cli/game/gamecli.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::cli {

// `m`'s server game with each rule's default filled in; kept for the process's life.
const ge::server::ServerGame& told_server_game(const net::NetModule& m);

std::vector<ge::gamecli::SideProgram> side_programs();

}  // namespace shooters_edge::cli
