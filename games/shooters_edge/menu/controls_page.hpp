// CUSTOMIZE CONTROLS' MODEL: the moves its rows show (`controls()`, or a game's own list on its
// menu table, `MenuTable::controls`; the row `c<i>` the i-th), the keys the game's binds give each
// (a game's own spelling of a move's command counts as the move), and a key bound to a move or a
// move's keys cleared, the way the classic page does it (a third key replaces both). The page
// itself is built and refreshed with the others (main_menu.hpp); waiting for the key is the game
// menu's (game_menu.hpp).
//
// ge:summary CUSTOMIZE CONTROLS: the moves, the keys bound to each, binding and clearing a move
// ge:keywords customize-controls controls bind_control unbind_control bound_keys keys_text binds
// ge:keywords controls-tabs controls_tab_page is_controls_page
// ge:skill ui console input
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"

namespace shooters_edge::menu {

// CUSTOMIZE CONTROLS: one move a row, the command a key is bound to and the row's words.
// `tab`: the set of rows it is listed in when a game splits the page (Quake III Arena's LOOK,
// MOVE, SHOOT, MISC); a list with no tabs is one page.
struct Control {
  std::string_view command = {};
  std::string_view text = {};
  std::string_view tab = {};
};
// The moves every game shares, in the classic page's order.
std::span<const Control> controls();
// The keys bound to exactly `command` in the game's binds, in the binds' order.
std::vector<std::string> bound_keys(const ge::console::Binds& binds, std::string_view command);
// The same, and the keys bound to any spelling the loaded game has for `command` (its command
// synonyms: Quake III's `+scores` is the move `+showscores`).
std::vector<std::string> bound_keys(const ge::console::Console& con, std::string_view command);
// A row's value: the keys upper case, as many as fit `kKeysChars` ("W, UP"), the wheel's as
// WHEEL UP and WHEEL DN; "---" with none.
inline constexpr size_t kKeysChars = 12;
std::string keys_text(const std::vector<std::string>& keys);
// `key` (a bind name: `w`, `mouse1`, `mwheelup`) bound to `command`; a move that had two keys
// already loses them first, as the classic menu does. False when `key` names no key.
bool bind_control(ge::console::Console& con, std::string_view command, std::string_view key);
// Every key bound to `command` unbound.
void unbind_control(ge::console::Console& con, std::string_view command);
// A split page's pages: the first tab is `controls` (the page every door opens), each other
// `controls_<tab>` in lower case; their tab rows are `tab:<page>` (main_menu.hpp kTabPrefix).
std::string controls_tab_page(std::string_view tab, bool first);
// The tabs of `list` in the order they first come (one empty tab for a list with none).
std::vector<std::string_view> controls_tabs(std::span<const Control> list);
// `page` is CUSTOMIZE CONTROLS or one of its tabs.
bool is_controls_page(std::string_view page);
// The row `c<i>`'s move in `list`; null when `id` names none.
const Control* control_of(std::string_view id, std::span<const Control> list = controls());

}  // namespace shooters_edge::menu
