// THE ROOM A SMALLER MENU HAS, for a look that draws its pages in places of their own on a fixed
// screen (320 x 200, 640 x 480). A page takes no more of the freed room than its rows need, so it
// stays one block (title, rows, the line about the row) that stands in the middle of the window or
// at its top (`menu_align`), and `menu_padding` keeps a strip free at the edges.
//
// ge:summary The freed room a page of a smaller menu takes, and where the page then stands
// ge:keywords menu_scale menu_fill menu_padding menu_align page-room smaller-menu menu-position
// ge:skill ui
// ge:test tests/shooters_edge_menu_modern_test.cpp
#pragma once

#include <algorithm>

#include "ui/menu_size.hpp"

namespace shooters_edge::menu {

struct PageRoom {
  float down = 0, across = 0;  // what the page gets over its own screen, screen px
  float lift = 0;              // how far its top then stands over the centred screen's, screen px
};

// `full` and `now`: window px a screen px at size 1 and at the size drawn; `needs`: how much taller
// than the screen's own room for them the page's rows are (0 or less: they fit).
inline PageRoom page_room(int window_h, float full, float now, float screen_w, float screen_h,
                          float needs, const ge::ui::MenuSize& size) {
  if (full <= now) return {};
  const float freed_w = screen_w * (full - now), freed_h = screen_h * (full - now);
  const ge::ui::MenuInset keep = ge::ui::menu_inset(window_h, freed_w, freed_h, size);
  const float down = (freed_h - 2 * keep.down) / now, across = (freed_w - 2 * keep.across) / now;
  PageRoom room;
  if (size.fill) {
    room.down = std::clamp(needs, 0.0f, down);
    room.across = across;
  }
  room.lift = (size.top ? down : room.down) / 2;
  return room;
}

}  // namespace shooters_edge::menu
