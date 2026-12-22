// QUAKE III ARENA'S OWN JOIN SETTINGS: its names for what the window sends a server and how it
// reads one, registered while it is the game loaded (q3_cvars.hpp's `add_q3_cvars`). The joined
// game (q3/net/q3_remote.hpp) reads them by name: what every game of its generation has
// (client/gen3_join_cvars.hpp, with this game's 40 snapshots a second asked for), then the
// player's info only this game sends and how its own moves are foreseen.
//
// ge:summary Quake III Arena's join settings: its player's info and its foreseen moves
// ge:keywords q3 cvars add_q3_net_cvars headmodel team_model teamtask cg_nopredict cg_errordecay
// ge:skill console net
// ge:test tests/shooters_edge_q3_net_cvars_test.cpp
#pragma once

#include "console/console.hpp"

namespace shooters_edge::client {

void add_q3_net_cvars(ge::console::Console& c);

}  // namespace shooters_edge::client
