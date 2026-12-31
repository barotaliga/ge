// A SERVER'S RECORDING READ INTO TRAINING ROWS for the bots' net (docs/goals/M82.md § M82e): our
// own replay file (`.ged`, engine/server/record.hpp) of a match a classic server ran, with its
// commands track (`sv_demo_inputs 1`, engine/replay/commands.hpp), gives EVERY player's samples,
// where a client recording (demo_rows.hpp) gives its recorder's alone.
//
// ONE PASS, the game's own watcher stepped over the frames track (as engine/server/playback.hpp
// plays it: the first keyframe, then every frame), the commands track read beside it. A server
// writes a frame's commands and the frame at the same moment, after the frame ran them, so each
// player's commands of a frame start from his place in the frame BEFORE: a sample is that place
// (the game's `WatchPlaceFn`, server/watch_place.hpp) and the frame's keys. A frame with several
// commands of one player (a client sending faster than the server runs) gives one sample: the
// last command's moves, attack or jump held if any command held it.
//
// THE KEYS by the header's button names (`command_buttons`): the bit named `attack`, and `jump`
// or an up move. A player's track is cut into segments where he is not simply playing on: out,
// dead, a step of `kRowTeleport` units or more, a clock gap over `kRowGapS` (demo_rows.hpp's
// rules). A game whose watcher keeps no velocity has it taken from his places frame to frame.
// The samples then make rows through `rows_of_track` in the map's world, as a client recording's.
//
// ge:summary Our server recordings (.ged with the commands track) read into every player's samples
// ge:keywords ged-rows ged_row_tracks server-record commands-track training-rows every-player
// ge:keywords bot-ml behaviour-cloning sv_demo_inputs
// ge:skill shooterbots replay bots
// ge:test tests/shooters_edge_ged_rows_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "server/server.hpp"
#include "shooters_edge/client/demos/demo_rows.hpp"
#include "shooters_edge/server/watch_place.hpp"

namespace shooters_edge::client {

// A game's recordings read: its server game (the watcher) and its places.
struct GedRowGame {
  const ge::server::ServerGame* game = nullptr;
  server::WatchPlaceFn place = nullptr;
  int slots = 32;  // the player slots asked
};

struct GedPlayerTrack {
  int slot = 0;
  RowTrack track;  // `map` the recording's
};

struct GedRowRead {
  std::string map;
  std::vector<GedPlayerTrack> players;  // a slot that gave a sample, by slot
  int64_t frames = 0, commands = 0;
  int64_t paired = 0;  // commands that started from a place (a sample's or the frame's)
  double seconds = 0;
};

// `file` (a server's replay file) read. False with the reason and the next step when it is no
// replay file, has no commands track, or the watcher refuses a frame.
bool ged_row_tracks(std::span<const uint8_t> file, const GedRowGame& g, GedRowRead& out,
                    std::string& error);

}  // namespace shooters_edge::client
