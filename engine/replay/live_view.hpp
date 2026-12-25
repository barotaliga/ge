// ACTION REPLAYS OVER WHAT A PERSON WATCHES, AND A WAY BACK IN A LIVE MATCH (docs/replays.md
// § Action replays). A match still being played may be paused, rewound, slowed and returned to live
// with the keys, bar and words of a finished recording (viewer_face.hpp); in both, the big moments
// are shown again by themselves in slow motion, and by hand.
//
// THREE MODES. `home`: the game plays as it does with none of this, a live match at its live pace,
// a recording by its own step. `behind` (live only): the watcher left live; the face's pause and
// speed drive the picture. `replay`: an action replay (action_replay.hpp) is on. A pause holds it,
// `leave` skips it, a jump ends it.
//
// LIVE (`live_step`): the match does not wait. A replay starts when the picture has been quiet for
// `quiet_s`; after it the picture is live again, what happened meanwhile unseen, and a new moment
// worth as much cuts it short in time to be seen live. A jump to within `lag_s` of the newest
// moment is a return to live, and so is catching up at more than the match's pace.
//
// A RECORDING (`recording_step`): the match waits. After a replay it goes on where it stopped, so
// nothing is missed, and a match that finds no quiet is stopped for one after `patience_s`.
//
// In both a moment replays by itself once at most, only after the watcher has played through it, no
// older than `stale_s`, `rest_s` after the last one, the one worth most (`replay_worth`) first,
// whether or not the camera was on it: a moment worth seeing twice is the game's weight to give.
//
// THE GAME'S HALF: a recording it can seek (live: the bytes a node sent so far, apart from the scan
// that reads the newest bytes for moments); the facts below; and doing what the plan says, in
// order: `seek_s`, then its own pace (`home`) or `play_s`. While `follow` is set the camera is on
// that subject; after, it is the watcher's own choice again.
//
// ge:summary Action replays over a live match or a recording, and a live match's way back: pause,
// ge:summary rewind, slow, back to live
// ge:keywords replay live tv watch rewind pause behind back-to-live dvr time-shift action-replay
// ge:keywords instant-replay automatic quiet live_step recording_step live_offer skip live-view
// ge:keywords add_live_words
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
  bool replays = true;    // big moments replay by themselves (`demo_replays`)
  double quiet_s = 2.5;   // the quiet a replay waits for, s
  double rest_s = 15;     // the least live picture between two replays, s
  double stale_s = 60;    // a moment older than this is never replayed by itself
  double patience_s = 8;  // a recording: the wait for quiet before the match is stopped, s
  double lag_s = 2;       // how far behind the newest moment the game's live picture runs
  ReplayPolicy replay;    // demo_replay_speed and demo_replay_length set two of it
};

enum class LiveMode : uint8_t { home, behind, replay };

struct LiveView {
  LiveSettings settings;
  LiveMode mode = LiveMode::home;
  std::vector<Highlight> offered;   // not yet shown, in the order they came
  std::optional<Highlight> latest;  // the newest moment offered, for `replay` asked by hand
  std::vector<Highlight> shown;
  Highlight on;  // the moment in the replay on
  ReplayHead head;
  bool by_hand = false;   // it was asked for: nothing cuts it short
  double back_to_s = -1;  // where the replay on returns to; -1: live
  double rest_until = 0;  // the app's clock
  // A recording's: the stretch played through since the last jump, and the watcher's place in it.
  double played_from_s = -1, played_to_s = -1;
};

// The match before the step. Times are the recording's own, s.
struct LiveFacts {
  double now = 0;         // the app's clock
  double wall_s = 0;      // this frame's share of it
  double edge_s = 0;      // the newest moment received; a recording's length
  double first_s = 0;     // the oldest that can be played (a late viewer's keyframe)
  double playhead_s = 0;  // the picture's
  // The newest thing worth watching as it happens (a fight), s: of all received in a live match,
  // of all up to the playhead in a recording.
  double last_action_s = -1;
  bool seeking = false;  // a seek is still being worked off
  // No replay by itself now: the scoreboard, a menu, the live map, a benchmark, a film.
  bool hold = false;
  bool ended = false;                     // the broadcast is over
  std::span<const Highlight> highlights;  // every one found so far, in time order
};

struct LivePlan {
  std::vector<StepLine> lines;   // what to tell the watcher (viewer_step.hpp)
  std::optional<double> seek_s;  // first
  bool show_passed = false;      // print the messages the seek passes over
  bool home = false;             // then the game's own pace or step, else:
  double play_s = 0;             // this much of the recording
  int follow = -1;               // whose moment is on; -1: the watcher's own choice
};

// Moments that can no longer change (`MomentFeed::take_settled`).
void live_offer(LiveView& view, std::span<const Highlight> moments);

// One frame of a live match watched.
LivePlan live_step(LiveView& view, ViewerFace& face, const LiveFacts& facts);

// One frame of a finished recording, before the game's own step: `home` in the plan runs that step
// as ever (its asks are still on the face), else the plan is the whole frame.
LivePlan recording_step(LiveView& view, ViewerFace& face, const LiveFacts& facts);

// How far the picture is behind live, s (0 at home).
double behind_live(const LiveView& view, const LiveFacts& facts);

// `press_key` (viewer_face.hpp) with three keys more: S skips the replay on (its own key only while
// one is on), R shows the last moment again, B goes back to live (`live`: a live match's alone).
bool press_live_key(const LiveView& view, ViewerFace& face, bool live, uint16_t usage,
                    double length_s, double now);

// demo_live, demo_replay, demo_replay_skip, demo_replays, demo_replay_speed and demo_replay_length,
// beside `add_viewer_words`. Both the view and the face have to live as long as the console.
void add_live_words(console::Console& con, LiveView& view, ViewerFace& face);

// The tag over the picture while a replay is on: REPLAY, then `words` (whose moment and what).
// `x`, `y` is its top left; `scale` 1 is a 720-row picture. Nothing in any other mode.
void draw_replay_tag(ui::DrawList& list, const LiveView& view, std::string_view words, float x,
                     float y, float scale);

}  // namespace ge::replay
