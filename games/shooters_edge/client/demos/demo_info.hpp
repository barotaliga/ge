// THE DEMO WATCHER'S TABLE OF EVERY PLAYER (`demo_info`), for a multiview recording watched in the
// window (demo_playback.hpp draws the table). The rows are laid out by the engine's roster
// (replay/roster_layout.hpp); this fills each code from the recording's stats.
//
// - THE ROWS: one per slot with a name that is not a spectator, in slot order, both teams mixed;
//   with `demo_info_header` a header row above them in the warning colour.
// - THE ROW'S TEXT is `demo_info_setup` (default `%p%n [%l] %h/%a %w`, the brackets the font's gold
//   ones) with its codes filled in: `%n` the name, `%h` health, `%a` armour, `%f` frags, `%l` the
//   place he is in (`loc`'s names; `someplace` with none), `%w` the weapon in hand and its
//   ammunition (`rl:23`, the `tp_name_*` words), `%W` the best weapon owned and its ammunition,
//   `%v` his autotrack rating's kit part (demo_autotrack.hpp), six decimals; `%P` (ping) and `%p`
//   (powerups) print nothing (a recording keeps neither for every player). A width between `%`
//   and the letter pads: right-aligned, or left with a minus (`%-12n`); longer text is not cut. An
//   unknown letter is dropped with its `%`; a `%` with nothing after ends the row. In the header
//   each code is a word (`Nick`, `Health`, `Armor`, `Frags`, `Location`, `Cur.Weap.`, `Best
//   Weap.`, `Value`, `Ping`, `Powerup`) at the same width.
// - THE PLACE: the top left, the first row one of the demo clock's cells down.
//
// ge:summary The demo watcher's table of every player (demo_info)
// ge:keywords demo_info demo_info_setup demo_info_header player-table demo_info_lines
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_info_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "replay/roster_layout.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

inline const char* const kMvdInfoSetup = "%p%n \x10%l\x11 %h/%a %w";

// The table's rows for `d` (a multiview demo: none for another kind or the intermission): the
// header first when `header`. `con` gives the `tp_name_*` words, `places` the place names (null:
// someplace).
std::vector<ge::replay::RosterLine> demo_info_lines(const Demo& d, const std::string& setup,
                                                    bool header, const ge::console::Console& con,
                                                    const PlaceNames* places);

}  // namespace shooters_edge::client
