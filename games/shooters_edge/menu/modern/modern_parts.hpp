// WHAT A GAME HANDS THE MODERN MENU (`MenuTable::modern`; modern_menu.hpp puts it together).
//
// ge:summary The rows, keys and kept pages a game adds to the modern menu
// ge:keywords modern-menu menu_modern modern-parts modern-row keep-pages
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

// A row of a game's own: in the place of the shared row with its page and id, or after the row
// `after` of its page (empty or not there: before the page's foot).
struct ModernRow {
  Entry entry;
  std::string_view after = {};
};

struct ModernParts {
  std::span<const ModernRow> rows = {};
  std::span<const std::string_view> without =
      {};                                // shared rows left out, "page/id"; a key, "keys/+use"
  std::span<const PageTitle> keep = {};  // pages of its own menu that stay, and titles
  std::span<const Control> keys = {};    // its keys, `tab` the heading they stand under
};

}  // namespace shooters_edge::menu
