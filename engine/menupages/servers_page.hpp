// THE SERVERS PAGE: a game's server browser over the engine's directory (net/directory.hpp: the
// LAN's games and the rendezvous's listed ones, merged and pinged), for the player to find a game
// and join it (docs/networking.md § The server browser).
//
// - THE TOP ROWS: SORT (by ping, by players, by name: a choice) and FIND (a text row: a part of
//   the name, as typed), then a row a game the filter passes, in the sort's order.
// - A GAME'S ROW reads its name, seated/max and its ping ("--" while none answered); a locked one
//   is marked (a password) and a full one dimmed. Its hint says where it was found and its phase.
// - ACCEPT on a game picks it: `take_picked` gives the route to join (straight to its LAN address,
//   or through the rendezvous by its session's id). REFRESH asks the directory again
//   (directory_refresh). With no game: "Looking for games..." while the directory is not done,
//   "No games found" when it is.
//
// ge:summary The servers page: the directory's games as rows, sorted, found by name, picked to join
// ge:keywords servers-page server-browser browse join directory sort find ping refresh
// ge:keywords menupages server_row
// ge:skill ui net
// ge:test tests/menupages_servers_page_test.cpp
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "net/directory.hpp"
#include "ui/menu.hpp"

namespace ge::menupages {

// A game's row: "NAME  3/8  42 ms" ("--" unpinged), " (password)" after a locked game's.
std::string server_row(const ge::net::DirectoryEntry& e);

class ServersPage {
 public:
  // The page `id` filled from `d` as it stands at `now_us` (added the first time; the focus kept).
  void fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
            const ge::net::Directory& d, int64_t now_us);
  // A frame's menu event: SORT or FIND changed (the rows follow at the next fill), a game picked.
  // True when one was its.
  bool event(const ge::ui::MenuEvent& e, const ge::ui::Menu& menu);
  // The REFRESH press on its page: the directory asked again. True when it was up.
  bool refresh(const ge::ui::Menu& menu, ge::net::Directory& d, int64_t now_us);

  // The game picked (none: nullopt), taken.
  std::optional<ge::net::JoinRoute> take_picked();
  ge::net::DirectorySort sort() const { return sort_; }
  const std::string& find() const { return find_; }

 private:
  std::string page_;
  ge::net::DirectorySort sort_ = ge::net::DirectorySort::ping;
  std::string find_;
  std::vector<ge::net::DirectoryEntry> shown_;  // the rows' entries, in order
  std::optional<ge::net::JoinRoute> picked_;
};

}  // namespace ge::menupages
