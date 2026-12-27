// JOIN A GAME's keys and columns (servers_page.hpp).
//
// ge:summary Shooter's Edge's JOIN A GAME: the menu's keys and pointer as the browser page's
// ge:keywords server-browser servers page keys input menu-input browser-input
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_page.hpp"

#include <array>
#include <utility>

namespace shooters_edge::menu {

const ListColumnsSpec& server_columns() {
  static constexpr std::array<std::string_view, 8> kNames = {"name", "map", "mode",  "players",
                                                             "ping", "mod", "state", "address"};
  static constexpr ListColumnsSpec kSpec{
      .names = kNames,
      .setting = "sb_columns",
      .fallback = "name map mode players ping",
      .help =
          "The columns of the server list, from the left; one left out is not shown. C on JOIN "
          "A GAME arranges them.",
      .values =
          "TEXT: the columns in order, any of name, map, mode, players, ping, mod, state and "
          "address"};
  return kSpec;
}

void ServersPage::attach(ge::console::Console& con) {
  ServerBrowser::attach(con);
  columns_.bind(con);
}

bool ServersPage::open() {
  columns_.close();
  columns_note_.clear();
  return ServerBrowser::open(game);
}

void ServersPage::take_sheet(std::vector<ge::ui::Rect> rows,
                             std::vector<ge::browser::LookButton> buttons,
                             const ge::ui::Rect& heads, std::vector<ge::ui::Rect> column_cells) {
  heads_ = heads;
  column_cells_ = std::move(column_cells);
  take_layout(std::move(rows), std::move(buttons));
}

ge::browser::BrowserResult ServersPage::input(const ge::ui::MenuInput& in) {
  if (columns_.up()) {
    columns_.input(in, column_cells_, columns_note_);
    return ge::browser::BrowserResult::none;
  }
  if (in.letter == 'c' || (in.click && heads_.contains(in.pointer_x, in.pointer_y))) {
    columns_.arrange();
    return ge::browser::BrowserResult::none;
  }
  ge::browser::BrowserInput keys;
  keys.back = in.back;
  keys.refresh = in.refresh;
  keys.join = in.accept;
  keys.up = in.up;
  keys.down = in.down;
  keys.left = in.left;
  keys.right = in.right;
  keys.full = in.letter == 'f';
  keys.empty = in.letter == 'e';
  keys.mode = in.letter == 'm';
  keys.ping = in.letter == 'p';
  keys.flip = in.letter == 'o';
  if (in.letter >= '1' && in.letter <= '9') keys.filter = in.letter - '1';
  keys.pointer = {in.pointer_x, in.pointer_y};
  keys.moved = in.pointer_moved;
  keys.click = in.click;
  return ServerBrowser::input(keys);
}

}  // namespace shooters_edge::menu
