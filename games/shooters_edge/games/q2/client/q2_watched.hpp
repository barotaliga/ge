// QUAKE II'S SIDE OF RECORDING THE PLAYER WATCHED (client/module/watched_row.hpp): the player
// state its frames send whole (his place and speed to an eighth of a unit, what he stands on, the
// move's own timers), what a command of its players asked for as keys, and its own move over the
// map's brushes.
//
// ge:summary Quake II's side of recording the player watched: his moments, commands, keys and move
// ge:keywords watched-row q2_watched_row controls_record watched-player quake2
// ge:skill input shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#pragma once

#include "shooters_edge/client/module/watched_row.hpp"

namespace shooters_edge::client {

struct DemoState;

extern const WatchedRow kQ2WatchedRow;

// The slot a spectator on a server follows, off his bar (it names the player's skin line, whose
// numbers start further on under the extended limits); -1: he follows nobody.
int q2_followed(const DemoState& s);

}  // namespace shooters_edge::client
