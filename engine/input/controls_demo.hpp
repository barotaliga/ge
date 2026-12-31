// WAYS CUT OUT OF A DEMO (docs/input.md § A way cut from a demo): a demo read on its own, without
// the game's window, into one player's controls for a stretch of it; and the stretches found that
// go from one place on the map to another.
//
// A GAME HANDS IN one `ControlsDemoReader` for each kind of demo it reads. It gives every player's
// every moment, in the demo's order, as the same `Watched` its window gives for the player being
// watched (controls_watch.hpp), and before them, and again whenever the map changes, what a
// recording's head needs.
//
// ge:summary A player's controls cut out of a demo file, and the stretches between two places found
// ge:keywords controls-demo demo-to-controls cut-way find-way extract-movement movement-from-demo
// ge:keywords from-to start-near end-near item-places ControlsDemoReader pov stretch
// ge:skill input move-scripts
// ge:test tests/input_controls_demo_test.cpp
#pragma once

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "input/controls_file.hpp"
#include "input/controls_watch.hpp"

namespace ge::input {

// What a demo says beside its players' moments.
struct ControlsDemo {
  ControlsStart start;  // the facts a play-back's map is loaded by (`ControlsHost::describe`)
  WatchHands hands;
  FitStep moves;  // the game's movement, for a demo without commands
  // The map's things by name ("quad damage", "red armor"), when the game can read the map.
  std::vector<std::pair<std::string, std::array<double, 3>>> places;
};
// A moment of any player; false: enough was read.
using ControlsMoment = std::function<bool(const Watched&)>;

struct ControlsDemoReader {
  std::string_view ending;  // ".ged": the demos it reads
  // Reads `path`, filling `demo` before the first moment and at every change of map. `Watched::t`
  // is the time the play bar and `demo_seek` show. False with `error` when it cannot be read.
  std::function<bool(const std::string& path, ControlsDemo& demo, const ControlsMoment& moment,
                     std::string& error)>
      read;
};

struct ControlsCut {
  std::string player;  // his number, his name, or a part of it no other player has
  double from = 0, to = 0;
};
struct ControlsCutResult {
  ControlsFile file;
  bool exact = false;  // his own commands
  double seconds = 0;  // what was cut
  std::string ended;   // why it ended before `to`, in a player's words
  std::string name;    // the player's
  std::vector<std::pair<int, std::string>> players;  // everyone met up to `to`
};
// False with `error` when nothing could be cut.
bool cut_controls(const ControlsDemoReader& reader, const std::string& path, const ControlsCut& cut,
                  ControlsCutResult& out, std::string& error);

struct ControlsSearch {
  std::string start, end;  // "x,y,z", or a thing's name or a part of it
  std::string player;      // "" everyone
  double near = 64;        // how close to each he must come
  double within = 30;      // the longest a stretch may take, seconds
};
struct ControlsStretch {
  int player = 0;
  std::string name;
  double from = 0, to = 0;
  double speed = 0;  // as he starts: a way begun running is not begun standing still
};
// Every stretch in which a player went from the one to the other alive, the quickest first. False
// with `error` when the demo cannot be read or a place is not known.
bool find_controls(const ControlsDemoReader& reader, const std::string& path,
                   const ControlsSearch& search, std::vector<ControlsStretch>& out,
                   std::string& error);

}  // namespace ge::input
