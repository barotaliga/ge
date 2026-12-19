// WHAT A WATCHER TYPES, AND WHAT THE FACE PRINTS (docs/replays.md § The viewer's face). Every game
// gets the same console vocabulary for watching a recording, kept as one table so a game adds
// nothing of its own but hooks; the names are the ones players have long typed (`demo_` and a
// verb). The words only leave asks on the face (viewer_face.hpp), which the next step folds; the
// settings are bound straight to the face's fields, so the face has to live as long as the console.
//
// The game's part (`ViewerHooks`): being told when the followed seat changes, an optional reader
// for a jump written its own way, the marks to list, and a seat's shown name.
//
// Text the face shows comes from here too: the marks as console rows, the bar's heading and the
// clock drawn over the picture, with where that clock sits.
//
// ge:summary What a watcher types to drive a recording, as one table, plus the face's settings and
// ge:summary its printed text: marks as rows, the bar's heading, the clock over the picture
// ge:keywords replay viewer console vocabulary word-table settings marks-listed heading clock
// ge:keywords watcher hooks add_viewer_words add_viewer_overlays demo_clock demo_keys
// ge:skill replay console
// ge:test tests/replay_viewer_words_test.cpp
#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "replay/highlights.hpp"
#include "replay/viewer_face.hpp"
#include "ui/draw.hpp"

namespace ge::replay {

struct ViewerHooks {
  // The followed slot changed (`demo_track`).
  std::function<void(int slot)> watched;
  // The game's own reading of a jump's argument; true when it took it (a share of the length).
  std::function<bool(ViewerFace& face, std::string_view arg)> own_jump;
  // The highlights to list: the followed player's (`all` false) or everyone's.
  std::function<std::vector<Highlight>(bool all)> highlights;
  // A slot's shown name, for the list.
  std::function<std::string(int slot)> name_of;
};

// Every word and setting put on `con`, each acting on `face`.
void add_viewer_words(console::Console& con, ViewerFace& face, const ViewerHooks& hooks);
// demo_clock and demo_keys over `face.settings`, apart while a game still registers its own
// (M119f); `add_viewer_words` takes them in once none does.
void add_viewer_overlays(console::Console& con, ViewerFace& face);
// What demo_keys prints, once, for a recording that kept no player's keys.
inline constexpr std::string_view kNoKeysLine =
    "This recording keeps no player's keys: only a player's own recording and a server's "
    "recording with sv_demo_inputs 1 have them.";

// `list` as console rows, counted from 1 when `numbered`; one row saying there are none when empty.
std::vector<std::string> marks_listed(std::span<const Highlight> list, bool numbered,
                                      const std::function<std::string(int)>& name_of);

// The bar's title: the map alone for one player's own recording, else the followed name and the
// map; then the number of highlights.
std::string bar_title(bool own_view, std::string_view watched, std::string_view map,
                      int highlights);

// The overlay clock: whole seconds as two-digit hours, minutes and seconds (hours past 99 wrap;
// below zero reads as zero).
std::string overlay_clock(double seconds);

// Where the overlay clock's text starts: `cells` (each 1.3 times `caption_px`) from the safe
// area's left and top, or, when negative, from its right (the text right-aligned, `text_w` wide)
// and up from `hud_top`. Returns the left of the text and its top.
ui::Vec2 overlay_clock_at(ui::Rect safe, float hud_top, float caption_px, float cells_x,
                          float cells_y, float text_w);

}  // namespace ge::replay
