// THE GAME'S MULTIPLAYER SERVERS IN THE SERVER LIST: what the engine's list (net/server_list.hpp)
// asks a server of this game and its master, and how their answers read.
//
// - **A server** is asked `getstatus`. Its info text gives the name, the map, the seats, whether a
//   password is wanted, and `g_gametype` the kind of match: 5 `objective`, 6 `stopwatch`,
//   7 `checkpoint`, 8 `capture-hold`. The game's own folder is told as no folder at all.
// - **A master** is asked `getservers 60 empty full`: servers of the multiplayer program's
//   protocol, those with nobody in and those with no seat left too. It answers in one or more
//   datagrams of six-byte addresses.
// - The campaign is one player's: it is served to its own window and stands on no list.
//
// ge:summary Return to Castle Wolfenstein's multiplayer servers asked for the engine's server list
// ge:keywords rtcw server-list server-browser getstatus getservers master rtcw_query lan-ports
// ge:skill net shooter
// ge:test tests/rtcw_list_test.cpp
#pragma once

#include <cstdint>

#include "net/server_list.hpp"

namespace shooters_edge::net {

// A server takes the first of these ports that is free; a LAN is searched on all of them.
inline constexpr uint16_t kRtcwPorts[2] = {27960, 27963};
inline constexpr uint16_t kRtcwMasterPort = 27950;

ge::net::ServerQuery rtcw_query();

}  // namespace shooters_edge::net
