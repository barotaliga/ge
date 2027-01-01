// QUAKE'S AND QUAKEWORLD'S SIDE OF RECORDING THE PLAYER WATCHED (client/module/watched_row.hpp):
// where their recordings and streams have him, what one of their commands asked for as keys, the
// settings that make a key ask for as much, and QuakeWorld's player move over the map, by the
// match's own rules (its server info: `maxspeed`, `pm_ktjump`...).
//
// ge:summary Quake's side of recording the player watched: his moments, commands, keys and move
// ge:keywords watched-row q1_watched_row controls_record watched-player quakeworld
// ge:skill input shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#pragma once

#include "shooters_edge/client/module/watched_row.hpp"

namespace shooters_edge::client {

extern const WatchedRow kQ1WatchedRow;

}  // namespace shooters_edge::client
