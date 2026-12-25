// THE VIEWER'S FACE: what a person watching a recording drives, the same in every game. The
// settings and the paused flag, the asks a key, the bar or a typed word leave for the next step,
// what each key does, and a touch or a drag along the play bar (engine/ui/play_bar.hpp;
// docs/replays.md § The viewer's face). The console words that set it are in viewer_words.hpp.
//
// THE GAME'S HALF is its recording: it reads the length a scan found, seeks, plays a step of wall
// time, says whether the match is at its intermission, scans the highlights, and writes the words a
// player reads for each `StepNote`. Nothing here reads a clock or a file, so a test drives it with
// numbers.
//
// One step's asks folded into one seek are in viewer_step.hpp.
//
// ge:summary The viewer's face over a recording: settings, asks, keys, the bar's pointer,
// ge:summary times typed and speed steps
// ge:keywords replay viewer face transport asks seek skip share end highlight hop keys pointer
// ge:keywords play-bar bar-linger speed-steps read_clock_text plan_step intermission pause demo
// ge:skill replay
// ge:test tests/replay_viewer_face_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "ui/play_bar.hpp"

namespace ge::replay {

// Seconds of the app's clock a touch keeps the bar up.
inline constexpr double kBarLingerS = 3;

// How far the two skip keys go, s of the recording.
struct SkipLengths {
  double ahead_s{15};
  double back_s{5};
};

// The face's settings; viewer_words.hpp binds them to the console.
struct ViewerSettings {
  double speed{1};
  SkipLengths skip;
  bool quiet_jumps{true};   // passed-over messages stay unprinted on a jump
  double keep_every_s{10};  // seconds between kept copies for going back; 0 keeps none
  int bar{1};               // 0 never, 1 a while after a touch (and while paused), 2 always
  int smoothing{2};         // frames drawn between: 0 not at all, 1 straight, 2 speed carried
  int watched{-1};          // the slot followed; -1 the lowest slot playing
  // THE OVERLAYS (viewer_words.hpp `add_viewer_overlays`): demo_clock 0 none, 1 the time on the
  // recording's own timeline since it began (paused playback does not move it), 2 the game time
  // the recording carries at the frame shown (overlay_clock's form, over the play bar's corner);
  // demo_keys 1 the followed player's keys (hud/keys_overlay.hpp) when the recording kept them.
  int clock{0};
  int keys{0};
};

// A share of the length asked for: to go to (`at`, 0..1, -1 none) or to skip by (`by`).
struct ShareAsk {
  double at{-1};
  double by{0};
};

// What the next step is asked to do; `plan_step` empties it.
struct ViewerAsks {
  ShareAsk share;
  bool finish{false};  // go near the end
  double skip_s{0};    // + on, - back
  int hops{0};         // + on, - back, a highlight each
  double seek_s{-1};   // -1: none
  // The action replays' alone (live_view.hpp), taken before `plan_step`, which drops them.
  bool live{false};    // back to live
  bool replay{false};  // the last moment again
  bool leave{false};   // the action replay on, skipped
};

struct ViewerFace {
  ViewerSettings settings;
  ViewerAsks asks;
  ui::PlayBarPointer pointer;
  float last_x{-1};
  float last_y{-1};
  double bar_until{-1};  // the app's clock until which the bar shows
  bool paused{false};
};

// A typed time: one to three parts split at colons, each a plain non-negative decimal number
// ("83", "1:23", "1:02:03"); none for anything else.
std::optional<double> read_clock_text(std::string_view text);

// The speed one step faster (dir > 0) or slower (dir < 0) from any speed, on the ladder 0.25, 0.5,
// 1, 2, 4, 8.
double speed_after(double speed, int dir);

// The bar kept up for `kBarLingerS` from `now`.
void linger(ViewerFace& face, double now);
// Whether the bar shows at `now`.
bool bar_shown(const ViewerFace& face, double now);

// A key went down this frame (its USB HID usage); false when the face does not answer it.
bool press_key(ViewerFace& face, uint16_t usage, double length_s, double now);

// This frame's pointer (`x`, `y` px, the left button `down`) on the bar laid out at `layout`.
// Returns the drag's landing to draw while a drag is under way, else -1.
double pointer_frame(ViewerFace& face, const ui::PlayBarLayout& layout, double length_s, float x,
                     float y, bool down, double now);

// Seconds of recording one step plays for `wall_s` of the app's clock (none while paused).
double play_seconds(const ViewerFace& face, double wall_s);

// The recording reached its end: with `hold` the face pauses on the last frame (keeping the bar a
// while if it was playing) and returns true, so the frame goes on as any other.
bool hold_at_end(ViewerFace& face, bool hold, double now);

}  // namespace ge::replay
