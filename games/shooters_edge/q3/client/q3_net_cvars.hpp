// QUAKE III ARENA'S OWN JOIN SETTINGS: its names for what the window sends a server and how it
// reads one, registered while it is the game loaded (q3_cvars.hpp's `add_q3_cvars`). The joined
// game (q3/net/q3_remote.hpp) reads them by name:
//
// - `cl_maxpackets` is the shared `cl_c2spps` under the game's name and default (30).
// - `cl_timenudge` moves the drawn time against the server's, -30 to 30 ms.
// - `cl_allowdownload` lets a pack the server names and the game lacks be fetched (off as the
//   game ships).
// - `rconaddress` is the game's spelling of `rcon_address`.
//
// ge:summary Quake III Arena's join settings: packets a second, the time nudge, downloads
// ge:keywords q3 cvars add_q3_net_cvars cl_maxpackets cl_timenudge cl_allowdownload rconaddress
// ge:skill console net
// ge:test tests/shooters_edge_q3_net_cvars_test.cpp
#pragma once

#include "console/console.hpp"

namespace shooters_edge::client {

void add_q3_net_cvars(ge::console::Console& c);

}  // namespace shooters_edge::client
