// A SERVER'S ANSWER AS A STATUS RECORD: what a server of any game said in its own protocol
// (`ServerInfo`, server_list.hpp) written as the record the engine's own nodes answer with
// (`Status`, status.hpp), so a browser's page and a hub show every server the same way.
//
// ge:summary A server's own answer (ServerInfo) as the engine's status record, for a page and a hub
// ge:keywords server-record status_of status-record server-browser hub phase team-colour team_rgb
// ge:keywords match-phase warmup time-left team-scores
// ge:skill net
// ge:test tests/hub_browse_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "net/server_list.hpp"
#include "net/status.hpp"

namespace ge::net {

// Where the match stands by the server's own word for it (`ServerInfo::state`).
StatusPhase phase_of(std::string_view state);
// A team's colour where nobody told it (a classic answer, a record that names its teams only): a
// colour's own name is that colour, any other team (a clan's tag) one of a set by its order.
uint32_t team_rgb(std::string_view team, size_t order);
// The teams, the most first, are the server's own word (`team_scores`), or else the roster's sums;
// none when only one is named.
Status status_of(const ServerInfo& info);

}  // namespace ge::net
