// QUAKE III ARENA'S SIDE OF RECORDING THE PLAYER WATCHED (client/module/watched_row.hpp): the
// player state its snapshots send (his place and speed, what he stands on, the move's own timers),
// what a command of its players asked for as keys, and its own move over the map's brushes.
//
// ge:summary Quake III Arena's side of recording the player watched: his moments, commands and move
// ge:keywords watched-row q3_watched_row controls_record watched-player quake3
// ge:skill input shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#pragma once

#include "shooters_edge/client/module/watched_row.hpp"

namespace shooters_edge::client {

extern const WatchedRow kQ3WatchedRow;

}  // namespace shooters_edge::client
