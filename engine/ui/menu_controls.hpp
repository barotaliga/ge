// THE CONTROLS PAGE: a game's moves, each a row showing the keys bound to its command, split into
// tab pages when the moves name tabs. Changing a row asks the game to wait for a key; the page then
// binds it (`bind`) or clears the move (`clear`) through the console's game-mode binds. The list
// of moves is the game's; docs/console.md § The config and controls pages.
//
// ge:summary The controls page: moves as rows of bound keys, tab pages, binding and clearing keys
// ge:keywords ui menu controls keys binds bind unbind moves tabs controls_page keys_label
// ge:skill ui console
// ge:test tests/ui_menu_controls_test.cpp
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "ui/menu.hpp"

namespace ge::ui {

struct Move {
  std::string command;               // what a key is bound to ("+attack")
  std::string words;                 // the row's words
  std::string tab{};                 // "" with every move: one page
  std::vector<std::string> older{};  // the game's earlier spellings of the command
};

// A move's keys as its row shows them: "---" for none, else upper case ("WHEEL UP", "WHEEL DN"
// for the wheel), as many as fit 12 characters joined by ", ", the first always.
std::string keys_label(const std::vector<std::string>& keys);

class ControlsPage {
 public:
  // Builds the pages in `menu`: `page` itself, then `page_<tab>` for each later tab.
  ControlsPage(Menu& menu, const std::string& page, std::vector<Move> moves);

  const std::vector<std::string>& pages() const { return pages_; }
  const std::vector<Move>& moves() const { return moves_; }
  // The move a row id names ("c<n>"), or none.
  std::optional<size_t> move_of(std::string_view row_id) const;
  // The keys whose game bind is one of the move's spellings, in the binds' order.
  std::vector<std::string> keys_of(size_t move, const console::Console& con) const;

  // Each row's keys and lighting from the console (null: none).
  void refresh(const console::Console* con);
  // The frame's events: tab rows swap pages; a changed row returns the move awaiting a key.
  std::optional<size_t> handle(const std::vector<MenuEvent>& events);
  // `pressed` bound to the move (a third key replaces the two before it); false: not a key.
  bool bind(size_t move, std::string_view pressed, console::Console& con) const;
  void clear(size_t move, console::Console& con) const;

 private:
  Menu& menu_;
  std::vector<Move> moves_;
  std::vector<std::string> pages_;
};

}  // namespace ge::ui
