// SETTINGS MOVED WHILE A SERVER RUNS: a game's server takes the console's settings again
// whenever one changes (`ServerGame::configured`). A few only mean something as it opens (which
// protocols it listens for, its own web port, its map repositories), so those stay as they were
// and the operator is told that the next start takes them.
//
// ge:summary Which of a game server's settings wait for its next start, and the line that says so
// ge:keywords live-settings configured next-start sv_protocol sv_map_repo
// ge:skill net console
// ge:test tests/shooters_edge_live_settings_test.cpp
#pragma once

#include <map>
#include <string>
#include <vector>

#include "server/server.hpp"

namespace shooters_edge::net {

// A line for each setting that moved from `was` to `now` and waits for the server's next start.
std::vector<std::string> settings_for_the_next_start(const ge::server::ServerConfig& was,
                                                     const ge::server::ServerConfig& now);

// The rules a running match goes on with: `now`'s, but each one that a vote moved past `told` (the
// settings last taken) stays as the vote left it unless the console has moved it since.
std::map<std::string, std::string> rules_with_votes(
    const std::map<std::string, std::string>& running,
    const std::map<std::string, std::string>& told,
    const std::map<std::string, std::string>& now);

}  // namespace shooters_edge::net
