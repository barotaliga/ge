// A PLAYER'S PLACE IN A WATCHED RECORDING: what each classic game's watcher (its
// `ServerGame::watch_*` hooks, engine/server/playback.hpp) knows of one player at a frame, in the
// same words for every game, so code that reads every game's server recordings (training rows,
// client/demos/ged_rows.hpp) asks each game the same question. Each game's module fills it from its
// own kept match: QuakeWorld's multiview state, Quake II's player views, Quake III Arena's player
// states.
//
//   in         the slot holds a player playing (not empty, not a spectator)
//   alive      he is alive and moving under his own keys
//   origin     where he stands, units
//   velocity   his speed, units a second, when the game's watcher keeps it (`has_velocity`);
//              a reader that needs one where it does not takes it from the places frame to frame
//   pitch,yaw  his view, degrees
//
// ge:summary A player's place at a frame of a watched server recording, the same for every game
// ge:keywords watch-place watch_place server-record playback player-place training-rows
// ge:skill replay shooter
// ge:test tests/shooters_edge_ged_rows_test.cpp
#pragma once

#include "shooter/vec.hpp"

namespace shooters_edge::server {

struct WatchPlace {
  bool in = false, alive = false;
  ge::shooter::Vec3f origin, velocity;
  bool has_velocity = false;
  float pitch = 0, yaw = 0;
};

// A game's answer: slot `slot` of the watcher `watch` (its `watch_open`'s) into `out`, left as
// it came (not in) for a slot past the game's.
using WatchPlaceFn = void (*)(const void* watch, int slot, WatchPlace& out);

}  // namespace shooters_edge::server
