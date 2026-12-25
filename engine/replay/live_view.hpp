// WATCHING A MATCH STILL BEING PLAYED, WITH A WAY BACK (docs/replays.md § Action replays in a live
// match). The recording grows as it is watched; a watcher may pause it, go back in it, slow it and
// return to live, with the same keys, bar and words as a finished recording (viewer_face.hpp), and
// the big moments are shown again by themselves when the match is quiet.
//
// THREE MODES. `live`: the game draws its live picture at its own pace, as it does with none of
// this. `behind`: the watcher left it; the face's pause and speed drive the picture. `replay`: an
// action replay (action_replay.hpp) is on; it ends by itself, back where it was asked from.
//
// ONE STEP (`live_step`), each frame: what the watcher asked wins over everything, a replay
// included; a jump to within `lag_s` of the newest moment is a return to live, and so is catching
// up at more than the match's pace. Live, a moment offered (`live_offer`, off moment_feed.hpp) is
// replayed when: replays are on, the match has been quiet on screen for `quiet_s` with nothing
// newer received, the watcher has seen it, it is no older than `stale_s`, and `rest_s` have passed
// since the last one. The best goes first. A moment already shown is not shown by itself again.
//
// THE GAME'S HALF: a recording it can seek (the bytes a node sent so far) apart from the scan that
// reads the newest bytes for moments; the facts below; and doing what the plan says, in order:
// `seek_s`, then its live pace (`live`) or `play_s`. While `follow` is set the camera is on that
// subject; after, it is the watcher's own choice again.
//
// ge:summary Watching a live match with a way back: pause, rewind, slow, back to live, and the big
// ge:summary moments replayed by themselves when it is quiet
// ge:keywords replay live tv watch rewind pause behind back-to-live dvr time-shift action-replay
// ge:keywords instant-replay automatic quiet live_step live_offer live-view add_live_words
// ge:keywords press_live_key draw_replay_tag demo_replays demo_live
// ge:skill replay net
// ge:test tests/replay_live_view_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "replay/action_replay.hpp"
#include "replay/highlights.hpp"
#include "replay/viewer_face.hpp"
#include "replay/viewer_step.hpp"
#include "ui/draw.hpp"

namespace ge::replay {

struct LiveSettings {
  bool replays = true;     // big moments replay by themselves (`demo_replays`)
  double quiet_s = 2.5;    // the quiet a replay waits for, s
  double rest_s = 15;      // the least live picture between two replays, s
  double stale_s = 60;     // a moment older than this is never replayed by itself
  double least_score = 0;  // nor one scored under this
  double lag_s = 2;        // how far behind the newest moment the game's live picture runs
  ReplayPolicy replay;     // `demo_replay_speed` is its slow_rate
};

enum class LiveMode : uint8_t { live, behind, replay };

struct LiveView {
  LiveSettings settings;
  LiveMode mode = LiveMode::live;
  std::vector<Highlight> offered;   // not yet shown, in the order they came
  std::optional<Highlight> latest;  // the newest moment offered, for `replay` asked by hand
  std::vector<Highlight> shown;
  Highlight on;  // the moment in the replay on
  ReplayHead head;
  double back_to_s = -1;  // where the replay on returns to; -1: live
  double rest_until = 0;  // the app's clock
};

// The match before the step. Times are the recording's own, s.
struct LiveFacts {
  double now = 0;             // the app's clock
  double wall_s = 0;          // this frame's share of it
  double edge_s = 0;          // the newest moment received
  double first_s = 0;         // the oldest that can be played (a late viewer's keyframe)
  double playhead_s = 0;      // the picture's
  double last_action_s = -1;  // the newest thing worth watching live, of all received (a fight)
  bool seeking = false;       // a seek is still being worked off
  bool hold = false;          // no replay by itself now (the scoreboard, a menu, the live map)
  bool ended = false;         // the broadcast is over
  std::span<const Highlight> highlights;  // for the jump keys, in time order
};

struct LivePlan {
  std::vector<StepLine> lines;   // what to tell the watcher (viewer_step.hpp)
  std::optional<double> seek_s;  // first
  bool show_passed = false;      // print the messages the seek passes over
  bool live = false;             // then the game's own live pace, else:
  double play_s = 0;             // this much of the recording
  int follow = -1;               // whose moment is on; -1: the watcher's own choice
};

// Moments that can no longer change (`MomentFeed::take_settled`).
void live_offer(LiveView& view, std::span<const Highlight> moments);

LivePlan live_step(LiveView& view, ViewerFace& face, const LiveFacts& facts);

// How far the picture is behind live, s (0 while live).
double behind_live(const LiveView& view, const LiveFacts& facts);

// `press_key` (viewer_face.hpp) with two keys more: B back to live, R the last moment again.
bool press_live_key(ViewerFace& face, uint16_t usage, double length_s, double now);

// demo_live, demo_replay, demo_replays and demo_replay_speed, beside `add_viewer_words`. Both the
// view and the face have to live as long as the console.
void add_live_words(console::Console& con, LiveView& view, ViewerFace& face);

// The tag over the picture while a replay is on: REPLAY, then `words` (whose moment and what).
// `x`, `y` is its top left; `scale` 1 is a 720-row picture. Nothing in any other mode.
void draw_replay_tag(ui::DrawList& list, const LiveView& view, std::string_view words, float x,
                     float y, float scale);

}  // namespace ge::replay
