// THE MENU'S OWN SETTINGS, the same in every game that takes them: `menu_scale`, `menu_fill`,
// `menu_padding` and `menu_align` (menu_size.hpp) and `menu_advanced` (the simple and advanced rows
// of menu.hpp). A game binds them once, hands `size()` to its view and calls `apply` on its menu
// before each frame's input. A game whose pages cannot be drawn smaller binds with `sized` off, so
// none of the four is there to do nothing.
//
// ge:summary The settings of every menu: menu_scale, menu_fill, menu_padding, menu_align and
// ge:summary menu_advanced bound and applied
// ge:keywords ui menu settings cvar menu_scale menu_fill menu_padding menu_align menu_advanced
// ge:keywords simple advanced bind options
// ge:skill ui console
// ge:test tests/ui_menu_size_test.cpp
#pragma once

#include <cstdint>

#include "console/cvar.hpp"
#include "ui/menu.hpp"
#include "ui/menu_size.hpp"

namespace ge::ui {

struct MenuOptions {
  double scale = 1;
  bool fill = true;
  bool advanced = false;
  double padding = 0.05;
  int32_t align = 0;  // 0 the middle, 1 the top

  // All of them registered on these fields, which outlive the cvars.
  void bind(console::Cvars& cvars, bool sized = true);
  // `whole_pixels`: the game's letters are pixel art.
  MenuSize size(bool whole_pixels = false) const {
    return {static_cast<float>(scale), fill, whole_pixels, static_cast<float>(padding), align == 1};
  }
  void apply(Menu& menu) const { menu.show_advanced = advanced; }
};

}  // namespace ge::ui
