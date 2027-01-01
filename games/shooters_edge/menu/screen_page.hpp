// THE SCREEN ON THE MODERN MENU'S VIDEO PAGE: the engine's rows (`ge::ui::ScreenRows`: Display
// Mode, Display, Aspect Ratio, Resolution, Refresh Rate, Apply and the page that asks to keep the
// choice), the same in every game, with this menu's hints and the names other games' players search
// by. The window hands its desk in (`GameMenu::set_screen`); with none (a lab, a server) the page
// has none of them.
//
// ge:summary The modern menu's screen rows: the engine's lists placed, hinted and searchable
// ge:keywords screen-page display-mode resolution aspect-ratio refresh-rate keep-settings
// ge:keywords set_screen screen-desk video-page
// ge:skill ui platform
// ge:test tests/shooters_edge_menu_screen_test.cpp
#pragma once

#include <optional>
#include <vector>

#include "ui/screen_rows.hpp"

namespace shooters_edge::menu {

class ScreenPage {
 public:
  // The window's screen; null: no rows. It outlives the menu.
  void set_desk(ge::ui::ScreenDesk* desk) { desk_ = desk; }
  // The rows put on `menu`'s video page, just built anew; `shown` false: this menu has none.
  void build(ge::ui::Menu& menu, bool shown);
  // Each frame, before the menu's input; and its events after it.
  void refresh();
  void handle(const std::vector<ge::ui::MenuEvent>& events);
  // An event of these rows, which no row of the game's tables answers.
  bool owns(const ge::ui::MenuEvent& e) const;

 private:
  ge::ui::ScreenDesk* desk_ = nullptr;
  std::optional<ge::ui::ScreenRows> rows_;
};

}  // namespace shooters_edge::menu
