// EVERY PLAYER'S OWN RECORDING OUT OF A RECORDING OF THE WHOLE MATCH: a multiview recording (or a
// replay file or archive that packs one) holds every player; each player's view of it is written
// as a recording of one view, in the format a player's own program would have kept: a client
// recording or a single-player demo for the multiplayer and single-player protocols, the game's
// own for a game module's multiview format (demo_convert.hpp's pairs do the writing).
//
// WHO GETS A FILE: every slot that plays at any time in the recording (a watcher gets none), or
// the one slot asked for. A slot the target has no place for, or whose view holds no frame, is
// left out.
//
// THE PLAYER'S COMMANDS: a replay file whose commands track holds the players' commands (a server's
// recording with sv_demo_inputs 1) gives each exported client recording its player's own commands,
// each at its time among the packets, as his program records them (`with_commands`); a recording
// of several levels keeps them on the first level's file only, where the track's clock and the
// level's are one.
//
// THE NAMES: `<map>_p<slot>_<name>.<ext>`, the name in letters a file takes (left out where the
// recording names no one).
//
// ge:summary Every player's single-view recording written out of a multiview recording
// ge:keywords demo-export export_views every-player single-view multiview mvd qwd dem dm2 pov
// ge:keywords demos-export exported-view with_commands commands-track dem-cmd
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_export_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "replay/commands.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

struct ExportedView {
  int64_t commands = 0;  // the player's commands put in from the commands track
  std::string name;      // a file name for it
  std::string map;
  int level = 0;            // its place among the recording's levels, from 0
  int player = -1;          // the slot whose view it is
  std::string player_name;  // as the recording names the slot ("" when it names no one)
  int64_t frames = 0;       // source frames it holds
  std::vector<uint8_t> bytes;
};

// The format one view of `from` is written as by default: a multiview recording's a client
// recording, a module's multiview format the module's own. False when `from` holds one view.
bool export_target(DemoFormat from, DemoFormat& to);

// `recording` (any form `open_demo` takes) as one recording a player in format `to`. `pov` is
// the one slot to write, or -1 for every player. False with `error` when it does not read,
// holds one view only, or nobody (or not `pov`) plays in it.
bool export_views(const std::vector<uint8_t>& recording, int pov, DemoFormat to,
                  std::vector<ExportedView>& out, std::string& error);

// A client recording `qwd` with `player`'s commands of `track` put among its records by time (a
// command at the track's time t ms goes before the first record later than t / 1000 s), in place of
// the commands the conversion made up (moves off the velocity, no buttons). Returns the commands
// put in; 0, with `qwd` left as it is, when the track has none of his or `qwd` does not read whole.
int64_t with_commands(std::vector<uint8_t>& qwd, std::span<const ge::replay::TimedCommand> track,
                      int player);

// What `export_views` writes `recording` as when the caller names no format: its source's
// format in `from`. False with `error` when it does not open.
bool export_source(const std::vector<uint8_t>& recording, DemoFormat& from, std::string& error);

}  // namespace shooters_edge::client
