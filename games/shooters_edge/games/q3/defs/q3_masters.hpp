// The master servers Quake III Arena ships with (q3's row, `ServerAsks::shipped`): JOIN A GAME,
// `secli` and the hub ask them for Quake III Arena's servers on a fresh install, until the player
// switches one off (docs/networking.md § Masters every program shares). Each answered with live
// servers when it was put here (December 2026). None is ever told of a server.
//
// ge:summary The master servers Quake III Arena ships with, asked on a fresh install
// ge:keywords q3 masters shipped-masters default-masters server-list join-a-game
// ge:skill net shooter
// ge:test tests/shooters_edge_shared_masters_test.cpp
#pragma once

#include "net/shared_servers.hpp"

namespace shooters_edge::q3 {

inline constexpr ge::net::ShippedServer kShippedMasters[] = {
    {.name = "quake3arena", .address = "master.quake3arena.com:27950", .game = "q3"},
    {.name = "ioquake3", .address = "master.ioquake3.org:27950", .game = "q3"},
    {.name = "maverickservers", .address = "master.maverickservers.com:27950", .game = "q3"},
    {.name = "excessiveplus", .address = "master0.excessiveplus.net:27950", .game = "q3"},
};

}  // namespace shooters_edge::q3
