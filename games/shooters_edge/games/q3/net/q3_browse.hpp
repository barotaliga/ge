// QUAKE III ARENA BEFORE A MASTER: the master's port and the word its heartbeat names the game by.
// The answers, the bucket and the heartbeats' rounds are the kit's (gen3/browse.hpp).
//
// ge:summary Quake III Arena's master port and heartbeat word over the kit's browser answers
// ge:keywords q3 master heartbeat quakearena-1 master-port browse
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_browse_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "gen3/browse.hpp"

namespace shooters_edge::net {

constexpr uint16_t kQ3MasterPort = 27950;
constexpr std::string_view kQ3HeartbeatWord = "QuakeArena-1";

}  // namespace shooters_edge::net
