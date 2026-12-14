// THE VIEWER'S WORDS: the console words and settings that drive the viewer's face (viewer_face.hpp)
// in every game, and the text the face shows: the bar's title, the clock over the picture, and the
// highlights listed on the console (docs/replays.md § The viewer's face).
//
// The words keep the names players already type: demo_speed, demo_track, demo_pause, demo_seek,
// demo_jump, demo_jump_end, demo_skip, demo_next, demo_prev and demo_highlights. Five settings
// (the skips, the bar, quiet jumps and the kept copies) write the face's own fields, so the face
// must outlive the console it is added to. A game hands the hooks:
// who to tell when the followed slot changes, its own reader for its jump spelling, and its
// highlight list.
//
// ge:summary The viewer's console words and settings, the bar's title, the overlay clock and
// ge:summary its place, and highlights listed as console lines
// ge:keywords replay viewer words console commands settings demo_speed demo_seek demo_jump
// ge:keywords demo_skip
// ge:keywords demo_track demo_pause demo_bar title clock highlight-list add_viewer_words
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

// The words and settings above, added to `con`, acting on `face`.
void add_viewer_words(console::Console& con, ViewerFace& face, const ViewerHooks& hooks);

// The console's lines for `list`: numbered from 1 when `numbered` (the followed player's list), a
// line saying none were found when it is empty.
std::vector<std::string> highlight_lines(std::span<const Highlight> list, bool numbered,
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
