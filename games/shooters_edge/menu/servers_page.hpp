// SHOOTER'S EDGE'S SERVER BROWSER (MULTIPLAYER ▸ JOIN A GAME, `menu_servers`): the engine's page
// (engine/browser/server_browser.hpp: the masters, the LAN, the kept lists, the filters, the sort,
// the routes and the join) with what the loaded game hands it (`game`, filled off the game's
// network row by net/game_browse.hpp) and the looks the games draw it in: the engine's own
// (`draw`), the loaded classic game's letters (`draw_classic`, classic_pages.cpp), or a game's
// whole look (own_look.hpp's `servers`), which reads the page and gives its boxes back
// (`take_layout`).
//
// ge:summary Shooter's Edge's JOIN A GAME: the engine's server browser and the loaded game's half
// ge:keywords server-browser servers page join-a-game menu_servers sb_masters draw_classic
// ge:keywords browser-game own-look specify create
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "browser/server_browser.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/list_columns.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

// THE LIST'S COLUMNS (list_columns.hpp), arranged by the player and kept in `sb_columns`.
struct ServerColumn {
  enum : uint8_t { name, map, mode, players, ping, mod, state, address };
};
const ListColumnsSpec& server_columns();

class ServersPage : public ge::browser::ServerBrowser {
 public:
  ServersPage() { game.name = "shooters_edge"; }

  // What the loaded game gives the page; read at each open.
  ge::browser::BrowserGame game;

  bool asks_lan() const { return !list().config.lan.empty(); }
  // The page's settings and commands on `con`, which must outlive it.
  void attach(ge::console::Console& con);
  bool open();
  ge::browser::BrowserResult input(const ge::ui::MenuInput& in);
  // The columns being arranged (C, or a press on their heads): the keys are then theirs.
  ListColumns& columns() { return columns_; }
  // What the page has to say now ("": nothing).
  std::string said() const { return columns_note_.empty() ? note() : columns_note_; }
  // What a look over the whole window drew (servers_letters.hpp): the rows, its buttons, the
  // columns' heads and, while they are arranged, their rows.
  void take_sheet(std::vector<ge::ui::Rect> rows, std::vector<ge::browser::LookButton> buttons,
                  const ge::ui::Rect& heads, std::vector<ge::ui::Rect> column_cells);
  // In the loaded game's own letters (classic_pages.hpp); `t` blinks the cursor.
  void draw_classic(ge::ui::DrawList& list, const ClassicArt& art, int width, int height, double t);

 private:
  ListColumns columns_{server_columns()};
  std::string columns_note_;
  ge::ui::Rect heads_;
  std::vector<ge::ui::Rect> column_cells_;
};

// The pages a look's buttons beside the list open (`LookButton::door`): the row of the page under
// this one that is pressed in its place.
inline constexpr std::string_view kSpecifyDoor = "specify", kCreateDoor = "host";

}  // namespace shooters_edge::menu
