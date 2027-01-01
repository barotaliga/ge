// SHOOTER'S EDGE'S PICTURE QUALITY, 0 TO 10: one table of the settings each level writes
// (console/preset.hpp), the `r_quality` command over it and the menu's QUALITY row reading it.
//
// - LEVEL 0 is the classic look: the packs as they are, every classic-enhance switch off. LEVEL 9
//   is the picture as it ships, every default (a fresh config reads 9). LEVEL 10 adds what the
//   defaults leave out for its cost: every map light throwing the figures' shadows.
// - EACH STEP DOWN is about the same gain in frame rate (a sixth), by the measured price of each
//   setting (docs/perf.md, the `se-timedemo` lab), and each is a change a player sees: the soft
//   shadows with the mirrored water and the far land, the contact shade, the cloud and the
//   reflections, the shadows, water and sky; under 5 the picture is drawn at half the window's
//   size and then a quarter (quality.cpp says what each level adds).
// - `r_quality <level>` WRITES the cvars and nothing else: each is the player's to change after,
//   and a config saves them as it saves any. `r_quality` alone, and the menu's row, read the level
//   back from the cvars (`preset_level`): the level they match, else CUSTOM.
// - NOT IN IT: the sound's.
//
// The table is the one place the level's cvars are named: a renamed cvar is one word here, and
// tests/shooters_edge_quality_test.cpp fails a row the game's console does not register.
//
// ge:summary Shooter's Edge's picture quality 0 to 10: the table of what each level writes
// ge:keywords quality r_quality quality-preset quality-slider graphics-preset preset-table
// ge:keywords picture-quality classic-look custom menu-quality quality_table add_quality
// ge:keywords hold_level_zero add_classic vid_classic
// ge:skill console render
// ge:test tests/shooters_edge_quality_test.cpp
#pragma once

#include <vector>

#include "console/console.hpp"
#include "console/preset.hpp"

namespace shooters_edge::menu {

inline constexpr int kQualityLevels = 11;  // 0 .. 10
inline constexpr int kQualityShipped = 9;  // every default

// The table: a row a cvar, its value at each level, level 0 first.
const ge::console::PresetTable& quality_table();

// THE AUTO LEVEL (`r_quality auto`): the level follows the GPU's own work on the frame (its passes'
// busy time, `client/window/late_start.hpp` gpu_busy_ms: never the frame's interval, which vsync
// holds at the display's, nor the GPU's idle wait for a free drawable) against `r_budget`. Over
// each run of measured frames after a level settles, a median over the budget steps the level down
// and marks it too slow at this size; a median well under it steps up, never to a level found too
// slow and never past the shipped one. A new window size forgets what was too slow. A level typed,
// or a setting changed by hand, ends it.
struct QualityAuto {
  bool on = false;
  int ceiling = kQualityLevels;  // the lowest level found too slow at this size
  int settle = 0;                // frames left before a span counts
  std::vector<double> spans;
  int width = 0, height = 0;
};

// The `r_quality` command on `con` (after the picture's cvars are registered), with `auto` and
// `r_budget` when `automatic` is given (the window's; a lab passes none).
void add_quality(ge::console::Console& con, QualityAuto* automatic = nullptr);

// Classic mode alone (`vid_classic`, classic/classic_mode.hpp) on a console that offers no quality
// levels: the switch, and its hold on every setting `con` has that the original game had not.
void add_classic(ge::console::Console& con);
// That hold put on or taken off by hand, for a console whose classic mode follows more than the
// switch (client/window/page_settings.hpp).
void hold_classic(ge::console::Cvars& cvars, bool on);

// One drawn frame's GPU busy time in ms (NaN: not measured) at the window's size: the level
// `r_quality auto` stepped to this frame, or -1 when it held.
int quality_auto_frame(ge::console::Console& con, QualityAuto& a, double span_ms, int width,
                       int height);

// A build without classic enhance: the picture is level 0's, the game as it first looked. Each of
// the table's look settings `con` has (the classic look's) takes level 0's value as its default;
// the picture's size (`r_scale*`) keeps its own, the window's, since it is a frame-rate step and
// not a look; classic enhance's are not there at all. Called in place of `add_quality`.
void hold_level_zero(ge::console::Console& con);

}  // namespace shooters_edge::menu
