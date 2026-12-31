// QUAKE II'S OWN JOIN SETTINGS: its names for how the window joins a server and how long it waits
// for one, registered while it is the game loaded (q2_cvars.hpp's `add_q2_cvars`):
//
// - `net_ipv6` lets a server be joined by an IPv6 address, `net_ip6` the address sent from;
// - `rate` is the bytes a second a joined server may send (15000, more than Quake's), sent in the
//   player's user info;
// - `cl_timeout` waits 120 seconds for a quiet server where Quake's waits 60.
//
// ge:summary Quake II's join settings: IPv6, the rate a server may send, the time out
// ge:keywords q2 cvars add_q2_net_cvars net_ipv6 net_ip6 rate cl_timeout join-settings
// ge:skill console net
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

#include "console/console.hpp"

namespace shooters_edge::client {

void add_q2_net_cvars(ge::console::Console& c);

}  // namespace shooters_edge::client
