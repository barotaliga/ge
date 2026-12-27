// JOIN A GAME's keys and columns (servers_page.hpp).
//
// ge:summary Shooter's Edge's JOIN A GAME: the menu's keys and pointer as the browser page's
// ge:keywords server-browser servers page keys input menu-input browser-input
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_page.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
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
  con_ = &con;
  offer([this] { return game; });  // `quickjoin` typed before the page was ever open
}

std::string ServersPage::setting(std::string_view name) const {
  const ge::console::Cvar* v = con_ == nullptr ? nullptr : con_->cvars().find(name);
  return v == nullptr ? std::string() : v->value;
}

bool ServersPage::open() {
  if (previewing()) {  // joined from the look at a server last time: the page opens on the list
    ge::browser::BrowserInput back;
    back.back = true;
    ServerBrowser::input(back);
  }
  columns_.close();
  columns_note_.clear(), watch_note_.clear();
  return ServerBrowser::open(game);
}

void ServersPage::take_sheet(std::vector<ge::ui::Rect> rows,
                             std::vector<ge::browser::LookButton> buttons,
                             const ge::ui::Rect& heads, std::vector<ge::ui::Rect> column_cells) {
  heads_ = heads;
  column_cells_ = std::move(column_cells);
  take_layout(std::move(rows), std::move(buttons));
}

std::string ServersPage::said() const {
  if (!columns_note_.empty()) return columns_note_;
  if (!watch_note_.empty()) return watch_note_;
  if (!note().empty()) return note();
  const std::optional<ge::browser::WaitingFor> w = waiting();
  if (!w) return "";
  return "Waiting for a place on " + w->name + " (" + std::to_string(w->people) + "/" +
         std::to_string(w->slots) + "). Q stops waiting.";
}

int ServersPage::picked() const {
  return selected() >= 0 && selected() < static_cast<int>(rows().size())
             ? rows()[static_cast<size_t>(selected())]
             : -1;
}

ge::browser::BrowserResult ServersPage::input(const ge::ui::MenuInput& in) {
  // What it said of a server stands until the next key.
  if (in.letter != 0 || in.up || in.down || in.left || in.right || in.accept || in.back || in.click)
    watch_note_.clear();
  if (columns_.up()) {
    columns_.input(in, column_cells_, columns_note_);
    return ge::browser::BrowserResult::none;
  }
  ge::browser::BrowserInput keys;
  keys.back = in.back;
  keys.join = in.accept;
  keys.up = in.up;
  keys.down = in.down;
  keys.pointer = {in.pointer_x, in.pointer_y};
  keys.moved = in.pointer_moved;
  keys.click = in.click;
  if (wants_text()) {
    keys.typed = in.typed;
    keys.erase = in.erase > 0;
    keys.remove = in.del;
    return ServerBrowser::input(keys);
  }
  const bool on_heads = in.click && heads_.contains(in.pointer_x, in.pointer_y);
  if (view() == ge::browser::BrowserView::list && (in.letter == 'c' || on_heads)) {
    columns_.arrange();
    return ge::browser::BrowserResult::none;
  }
  // The page's letters as fields, none of them one of the menu's own keys (W, A, S, D and R:
  // engine/platform/menu_keys.hpp), which the browser's reading of typed text would take.
  keys.left = in.left;
  keys.right = in.right;
  if (previewing()) {  // a server looked at: LEFT and RIGHT the next one, UP and DOWN its players
    keys.up = in.left, keys.down = in.right;
    keys.left = in.up, keys.right = in.down;
  }
  keys.refresh = in.refresh;
  keys.preview = in.letter == ' ' || (previewing() && in.click);
  keys.find = in.letter == 'f';
  keys.panel = in.letter == 'v';
  keys.save = in.letter == 'k';
  keys.full = in.letter == 'u';
  keys.empty = in.letter == 'e';
  keys.mode = in.letter == 'm';
  keys.ping = in.letter == 'p';
  keys.flip = in.letter == 'o';
  keys.watch = in.letter == 't';
  keys.favourite = in.letter == 'l';
  keys.wait = in.letter == 'q';
  keys.friended = in.letter == 'n';
  keys.quick = in.letter == 'j';
  keys.routes = in.letter == 'x';
  if (keys.watch && picked() >= 0 && !facts(picked()).watchable) {
    const ge::net::ServerEntry& e = list().entries[static_cast<size_t>(picked())];
    watch_note_ = !e.answered && !stale(picked()) ? "No answer from it yet."
                  : e.info.max_spectators > 0     ? "Its places for spectators are taken."
                                                  : "It takes no spectators.";
    return ge::browser::BrowserResult::none;
  }
  if (in.letter >= '1' && in.letter <= '9') keys.saved = in.letter - '1';
  return ServerBrowser::input(keys);
}

}  // namespace shooters_edge::menu
