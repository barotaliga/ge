// CLASSIC MODE (vid_classic): one switch for the picture exactly as each game was first made.
// vid_classic 1 draws the classic picture (app/look.hpp's Picture::classic picks the drawing) and
// disables every later picture setting: each is HELD (`Cvars::lock`, owner "vid_classic") at the
// value that draws the original, and a player's change is refused with the reason and the way
// back ("Classic mode (vid_classic 1) has disabled r_bloom. Type vid_classic 0 to turn classic mode
// off."). vid_classic 0 frees them, back at the player's own values. r_quality 0 sets it.
//
// A picture setting is one of three kinds (the `variables` skill sorts them):
// - CLASSIC: a look the original could already draw (a later client's tint, brightness, a held
//   weapon's place): free in classic mode.
// - TRUTHFUL: the original's look drawn better than it could (smoothed motion, a sharper scale):
//   free, unless its quality row holds it (the upscaled packs, coloured light).
// - MODERN: our own look (bloom, live shadows, ragdolls, every effect): held. Two ways, chosen
//   where it is registered, never in a list of its own:
//   - a row of the quality table (Shooter's Edge's menu/quality.cpp, kRows): held at level 0's
//     value. Every classic-enhance switch is one.
//   - `classic_mode(cv.bind(...))` (or `classic_mode(cvar, "0")`) round the registration: held at
//     its default (a strength or a share: moot with its feature off, or the game's own at 1), or
//     at the value given (a feature that is on by default: "0", "off").
//
// The holds are kept in one list for the process (`classic_holds`), by name, so whichever console
// registers the setting, the switch's hold (`hold_classic_mode`) finds it.
//
// ge:summary Classic mode (vid_classic): its cvar, the settings it holds and the hold itself
// ge:keywords vid_classic classic-mode classic_mode classic_holds hold_classic_mode modern
// ge:keywords truthful lock disabled-setting picture-settings
// ge:skill classic console
// ge:test tests/shooters_edge_quality_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "console/cvar.hpp"

namespace ge::classic {

// vid_classic's spec, for whichever registers it first (the picture's cvars bind it to
// Picture::classic; a console with no picture adds it bare).
console::CvarSpec classic_switch_spec();

// The lock's owner, and the reason a held setting gives when a player tries to change it.
inline constexpr std::string_view kClassicModeOwner = "vid_classic";
std::string classic_mode_refusal(std::string_view name);

// A setting classic mode holds, besides the quality table's rows: at `held`, or at its default
// when `held` is empty.
struct ClassicHold {
  std::string name;
  std::string held;
};

// Marks `cvar` (just registered) as a modern setting vid_classic 1 holds, at `held` or (empty) its
// default; returns it, so it wraps a registration: `classic_mode(cv.bind({...}, &field));`.
console::Cvar& classic_mode(console::Cvar& cvar, std::string_view held = {});
// Marks a setting by name, for one registered where the wrapper cannot reach.
void classic_mode(std::string_view name, std::string_view held = {});
// Every setting marked, in the order first marked.
std::span<const ClassicHold> classic_holds();

// Holds `name` at `value` for classic mode, unless another owner (a ruleset) already holds it; a
// name no layer registers is skipped.
void hold_classic_one(console::Cvars& cvars, std::string_view name, std::string value);
// Every marked setting held (on) or every classic-mode lock taken away (off). The quality table's
// rows are held by its owner (menu/quality.cpp) beside this.
void hold_classic_mode(console::Cvars& cvars, bool on);

}  // namespace ge::classic
