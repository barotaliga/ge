// THE CROSSHAIR PAGE OF THE MODERN MENU, the same in every game: what its rows do beyond a setting
// each. The page is known by its Copy Code row (`modern/hud_pages.cpp`); a game's own crosshair
// page has none and is left alone.
//
// - **Gap, Thickness, Outline and Copy Code** shape and name the ten drawn styles only, so they are
//   dimmed while the crosshair is the game's own mark or the player's picture.
// - **Copy Code** puts the crosshair's code on the clipboard (`Host::copy`) and says it under the
//   page; **Paste Code** puts on the crosshair of the code there (`Host::paste`), or says what is
//   wrong with it. What was said stays until the focus moves on.
// - **The preview** (crosshair_preview.hpp) stands on the page whatever row has the focus, in the
//   game's own colours (`colours`).
//
// ge:summary The modern Crosshair page: rows dimmed off a drawn style, Copy Code and Paste Code
// ge:keywords crosshair-page copy-code paste-code crosshair_code share-code clipboard dimmed
// ge:skill ui
// ge:test tests/shooters_edge_menu_crosshair_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

inline constexpr std::string_view kCrosshairPage = "crosshair";
inline constexpr std::string_view kCopyCode = "crosshair_copy";
inline constexpr std::string_view kPasteCode = "crosshair_paste";

// Whether `page` is the modern menu's.
bool modern_crosshair_page(const ge::ui::Page& page);

class CrosshairPage {
 public:
  // The page's rows as they stand now: after every reading of the settings.
  void dress(ge::ui::Menu& menu, const Host& host);
  // A press on one of the two code rows: done, and true.
  bool event(const ge::ui::MenuEvent& e, const Host& host);
  // The loaded game's palette, read as the page opened: what a colour by number means.
  std::span<const uint8_t> colours() const { return colours_; }

 private:
  bool up_ = false;
  std::string row_, text_, said_;  // the row pressed last, its words since, and the answer
  std::vector<uint8_t> colours_;
};

}  // namespace shooters_edge::menu
