// JOIN A GAME's keys (servers_page.hpp).
//
// ge:summary Shooter's Edge's JOIN A GAME: the menu's keys and pointer as the browser page's
// ge:keywords server-browser servers page keys input menu-input browser-input
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_page.hpp"

namespace shooters_edge::menu {

ge::browser::BrowserResult ServersPage::input(const ge::ui::MenuInput& in) {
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
  keys.flip = in.letter == 'd';
  if (in.letter >= '1' && in.letter <= '9') keys.filter = in.letter - '1';
  keys.pointer = {in.pointer_x, in.pointer_y};
  keys.moved = in.pointer_moved;
  keys.click = in.click;
  return ServerBrowser::input(keys);
}

}  // namespace shooters_edge::menu
