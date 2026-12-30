// The master servers Quake ships with (q1's row, `ServerAsks::shipped`): JOIN A GAME, `secli` and
// the hub ask them for QuakeWorld's servers on a fresh install, until the player switches one off
// (docs/networking.md § Masters every program shares). Each answered with live servers when it was
// put here (December 2026). None is ever told of a server.
//
// ge:summary The master servers Quake ships with, asked on a fresh install
// ge:keywords q1 masters shipped-masters default-masters server-list join-a-game
// ge:skill net shooter
// ge:test tests/shooters_edge_shared_masters_test.cpp
#pragma once

#include "net/shared_servers.hpp"

namespace shooters_edge::q1 {

inline constexpr ge::net::ShippedServer kShippedMasters[] = {
    {.name = "quakeservers", .address = "master.quakeservers.net:27000", .game = "q1"},
    {.name = "fodquake", .address = "qwmaster.fodquake.net:27000", .game = "q1"},
    {.name = "quakeworld", .address = "master.quakeworld.nu:27000", .game = "q1"},
};

}  // namespace shooters_edge::q1
