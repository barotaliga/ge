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
// ge:summary A menu's size: menu_scale and menu_fill as a page's pixels a unit and its room
// ge:keywords ui menu size scale fill menu_scale menu_fill menu_space whole-pixels pixel-art units
// ge:keywords ui_scale smaller-menu letterbox design-size
// ge:skill ui
// ge:test tests/ui_menu_size_test.cpp
#pragma once

#include <algorithm>
#include <cmath>

namespace ge::ui {

inline constexpr float kLeastMenuScale = 0.25f;

struct MenuSize {
  float scale = 1;            // kLeastMenuScale to 1
  bool fill = true;           // a smaller menu spreads into the room it frees
  bool whole_pixels = false;  // `menu_space` only: a unit is a whole number of pixels

  float clamped() const { return std::clamp(scale, kLeastMenuScale, 1.0f); }
};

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
  const float spread = size.fill ? full / pixels : 1;
  MenuSpace out;
  out.pixels = pixels;
  out.width = design_w * spread, out.height = design_h * spread;
  if (size.whole_pixels) out.width = std::floor(out.width), out.height = std::floor(out.height);
  out.x = std::floor((w - out.width * pixels) / 2);
  out.y = std::floor((h - out.height * pixels) / 2);
  return out;
}

}  // namespace ge::ui
