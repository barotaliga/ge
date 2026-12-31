// ONE PLAYER'S RECORDING CUT TO A STRETCH OF ITS TIME: `replay merge --trim` keeps of every view
// only what all of them cover (docs/replays.md § Merging views), and a recording of a classic game
// can only be shortened by code that knows its messages.
//
// THE SAME FOR EVERY GAME:
//
// - THE STRETCH is whole frames: from the last one at or before the start to the first one at or
//   after the end (`trim_range`), so a cut never holds less than was asked for. Its times are the
//   ones a merge places the view by (demo_timeline.hpp).
// - BEFORE IT, what later records build on is told once, at the new start: the level with its
//   lists and baselines, and of everything said since then the last word on each thing
//   (`LastWords`: a name, a score, a light's pattern). What was only seen or heard then is gone.
// - THE FRAMES are the recording's own bytes. One that was told as a change from a frame before
//   the start is told whole instead.
// - AFTER IT the recording ends the way its format ends one.
// - THE CLOCK is the server's and is not touched, so what the frames say of time stays true.
//
// A GAME'S HALF is `ClientModule::demo_trim`: its recording in, the stretch, the shorter one out.
//
// ge:summary A player's recording cut to a stretch: its range in whole frames and the last words
// ge:keywords trim cut trim_ged trim_range lastwords last-word opening replay-merge stretch
// ge:keywords demo_trim shorten common-range
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_trim_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay/trim.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

struct TrimRange {
  DemoFormat format{};            // the recording's
  int64_t first = 0, last = 0;    // frames, counted as `next_frame` reads them; both are kept
  double clock_s = 0, end_s = 0;  // the state's time at each
  ge::replay::TrimCut cut;        // and the recording's own
};
// The frames of `recording` that cover `from_ms` to `to_ms` of its time. False with the reason:
// it does not read, or holds nothing then.
bool trim_range(const std::vector<uint8_t>& recording, int64_t from_ms, int64_t to_ms,
                TrimRange& out, std::string& error);

// What was said before the stretch and still holds, in the order it was last said.
class LastWords {
 public:
  // `message` said about `about`: it takes the place of what was said about that before. "": it
  // stands beside everything else.
  void say(std::string_view about, std::span<const uint8_t> message);
  void drop(std::string_view about);
  void clear() { said_.clear(); }
  // The messages in blocks of at most `most` bytes (one longer than that is a block alone).
  std::vector<std::vector<uint8_t>> blocks(size_t most) const;

 private:
  std::vector<std::pair<std::string, std::vector<uint8_t>>> said_;
};

// A replay file holding one player's recording (`pack_demo`) cut to the stretch, in a
// `ViewReader`'s terms (engine/replay/merge.hpp).
bool trim_ged(std::span<const uint8_t> ged, int64_t from_ms, int64_t to_ms,
              std::vector<uint8_t>& out, ge::replay::TrimCut& cut, std::string& error);

}  // namespace shooters_edge::client
