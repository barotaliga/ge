// THE SIZE A PLAYER WANTS A MENU AT: `scale` 1 is a menu as tall as its game made it, 0.5 half as
// large in both directions. `fill` says what a smaller menu does with the room it frees: spread
// into it (more rows in sight, more width for the words) or leave it empty round a smaller copy of
// the same page. At size 1 the two are the same, and nothing changes. A game binds the two settings
// with menu_options.hpp; the slab view takes them in `MenuStyle::size` (menu_view.hpp).
//
// A GAME THAT DRAWS ITS OWN PAGES asks `menu_space`: how many pixels one of its units is, how many
// units it has, and where they start. It is told in units of the page's design (320x200, 640x480),
// the largest that fits the window centred. With `fill` a smaller menu keeps that same stretch of
// the window, as more units of it, so size 0.5 lays a 320x200 page out on 640x400. A game whose
// letters are pixel art asks for `whole_pixels`, and a unit is then a whole number of pixels (one
// at the least, where the window holds the design at all): the size taken is the nearest there is.
//
// ROOM KEPT FREE: `padding` keeps a strip clear at each edge of the window, so a click beside a
// menu that fills has somewhere to go and the words keep off the glass. It is taken only from the
// room a smaller menu frees (`menu_inset`), so it does nothing at size 1. `top` stands a smaller
// menu at the top instead of the middle: without the fill the page itself, `padding` under the
// edge; with it a page shorter than its room, which is then the view's to do (the slab view does).
//
// ge:summary A menu's size: menu_scale and menu_fill as a page's pixels a unit and its room
// ge:keywords ui menu size scale fill menu_scale menu_fill menu_space whole-pixels pixel-art units
// ge:keywords menu_padding menu_align menu_inset padding inset align top centred
// ge:keywords ui_scale smaller-menu letterbox design-size
// ge:skill ui
// ge:test tests/ui_menu_size_test.cpp
#pragma once

#include <algorithm>
#include <cmath>

namespace ge::ui {

inline constexpr float kLeastMenuScale = 0.25f;
inline constexpr float kMostMenuPadding = 0.25f;

struct MenuSize {
  float scale = 1;            // kLeastMenuScale to 1
  bool fill = true;           // a smaller menu spreads into the room it frees
  bool whole_pixels = false;  // `menu_space` only: a unit is a whole number of pixels
  float padding = 0.05f;  // kept free at each edge, of the window's height: 0 to kMostMenuPadding
  bool top = false;       // a smaller menu stands at the top, not in the middle

  float clamped() const { return std::clamp(scale, kLeastMenuScale, 1.0f); }
};

struct MenuInset {
  float across = 0, down = 0;  // pixels
};

// What `padding` keeps free at the left and right and at the top and bottom of a window `window_h`
// pixels high, where the menu's size frees this many pixels each way: never more than those.
inline MenuInset menu_inset(int window_h, float freed_w, float freed_h, const MenuSize& size) {
  const float want =
      std::clamp(size.padding, 0.0f, kMostMenuPadding) * static_cast<float>(window_h);
  return {std::min(want, std::max(freed_w, 0.0f) / 2), std::min(want, std::max(freed_h, 0.0f) / 2)};
}

struct MenuSpace {
  float pixels = 1;             // one unit, in pixels
  float width = 0, height = 0;  // the room, in units: the design's, or more
  float x = 0, y = 0;           // where the room starts, in pixels
};

inline MenuSpace menu_space(int window_w, int window_h, float design_w, float design_h,
                            const MenuSize& size) {
  const auto w = static_cast<float>(window_w), h = static_cast<float>(window_h);
  float full = std::min(w / design_w, h / design_h);  // one unit at size 1
  float pixels = full * size.clamped();
  if (size.whole_pixels && full >= 1) {
    full = std::floor(full);
    pixels = std::clamp(std::round(full * size.clamped()), 1.0f, full);
  }
  const MenuInset keep =
      menu_inset(window_h, design_w * (full - pixels), design_h * (full - pixels), size);
  const auto room = [&](float design, float kept) {
    return size.fill ? (design * full - 2 * kept) / pixels : design;
  };
  MenuSpace out;
  out.pixels = pixels;
  out.width = room(design_w, keep.across), out.height = room(design_h, keep.down);
  if (size.whole_pixels) out.width = std::floor(out.width), out.height = std::floor(out.height);
  out.x = std::floor((w - out.width * pixels) / 2);
  out.y = std::floor((h - out.height * pixels) / 2);
  if (size.top && !size.fill) out.y = std::floor((h - design_h * full) / 2 + keep.down);
  return out;
}

}  // namespace ge::ui
