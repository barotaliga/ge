// The master servers Quake II ships with (q2's row, `ServerAsks::shipped`): JOIN A GAME, `secli`
// and the hub ask them for Quake II's servers on a fresh install, until the player switches one off
// (docs/networking.md § Masters every program shares). Each answered with live servers when it was
// put here (December 2026). None is ever told of a server.
//
// ge:summary The master servers Quake II ships with, asked on a fresh install
// ge:keywords q2 masters shipped-masters default-masters server-list join-a-game
// ge:skill net shooter
// ge:test tests/shooters_edge_shared_masters_test.cpp
#pragma once

#include "net/shared_servers.hpp"

namespace shooters_edge::q2 {

inline constexpr ge::net::ShippedServer kShippedMasters[] = {
    {.name = "maraakate", .address = "master.maraakate.org:27900", .game = "q2"},
    {.name = "quakeservers-q2", .address = "master.quakeservers.net:27900", .game = "q2"},
    {.name = "itbacon", .address = "master.itbacon.com:27900", .game = "q2"},
};

}  // namespace shooters_edge::q2
