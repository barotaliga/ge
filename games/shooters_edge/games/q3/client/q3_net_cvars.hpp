// QUAKE III ARENA'S OWN JOIN SETTINGS: its names for what the window sends a server and how it
// reads one, registered while it is the game loaded (q3_cvars.hpp's `add_q3_cvars`). The joined
// game (games/q3/net/q3_remote.hpp) reads them by name: what every game of its generation has
// (client/join/gen3_join_cvars.hpp, with this game's 40 snapshots a second asked for, and how own
// moves are foreseen), then the player's info only this game sends.
//
// ge:summary Quake III Arena's join settings: what only its servers read of the player
// ge:keywords q3 cvars add_q3_net_cvars headmodel team_model teamtask
// ge:skill console net
// ge:test tests/shooters_edge_q3_net_cvars_test.cpp
#pragma once

#include "console/console.hpp"

namespace shooters_edge::client {

void add_q3_net_cvars(ge::console::Console& c);

}  // namespace shooters_edge::client
