// ONE STEP OF THE VIEWER: the asks the face gathered (viewer_face.hpp) folded into at most one
// seek, with the lines the game says to the player about it (docs/replays.md § The viewer's face).
//
// ONE STEP (`plan_step`), in order: a share of the length (only once a scan knows the length), the
// end, a skip from the seek already asked or the playhead, the highlight hops one at a time, then
// the seek held inside the recording. With no seek the game plays `play_seconds` of the step.
//
// ge:summary One step of the viewer: shares, the end, skips and highlight hops folded into one
// ge:summary held seek, and the pause after a seek an intermission cut short
// ge:keywords replay viewer step plan_step seek skip share end highlight hop intermission fold
// ge:skill replay
// ge:test tests/replay_viewer_face_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "replay/highlights.hpp"
#include "replay/viewer_face.hpp"

namespace ge::replay {

// Where the recording stands before the step, s.
struct StepTimes {
  double playhead_s{0};
  double played_s{0};    // how far playback has come
  double scanned_s{-1};  // the length a scan found; negative: no scan has it yet
};

// What the game's recording says before the step.
struct StepFacts {
  StepTimes times;
  std::span<const Highlight> highlights;  // in time order
  bool intermission{false};
  double now{0};  // the app's clock
};

// What the game tells the player about the step, in its own words.
enum class StepNote : uint8_t {
  reached,        // a highlight jumped to: `at_s` and `text`
  none_ahead,     // no highlight after
  none_behind,    // no highlight before
  near_end,       // the end asked too close to it
  share_unknown,  // a share asked before the length is known
};

struct StepLine {
  std::string text;
  double at_s{0};
  StepNote what{StepNote::reached};
};

struct StepPlan {
  std::vector<StepLine> lines;
  std::optional<double> seek_s;      // held inside the recording; none: play the step
  bool show_passed{false};           // print the messages the seek passes over
  bool stop_at_intermission{false};  // halt early if the jump crosses a match's end screen
};

// The asks of `face` turned into one step's plan (the order above); the asks are emptied.
StepPlan plan_step(ViewerFace& face, const StepFacts& facts);

// After the game's seek: whether to pause there (an intermission met short of the asked time).
bool pause_after_seek(double asked_s, double landed_s, bool intermission);

}  // namespace ge::replay
