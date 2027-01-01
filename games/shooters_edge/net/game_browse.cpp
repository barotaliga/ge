// JOIN A GAME in the loaded game's words (game_browse.hpp).
//
// ge:summary The server list's protocol, ports and routes picked by the loaded game's id
// ge:keywords server-browser join-a-game browse_for browse_game q2 qw lan-ports master-port
// ge:skill net ui
// ge:test tests/shooters_edge_q2_browse_test.cpp
#include "shooters_edge/net/game_browse.hpp"

#include <utility>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/shared_masters.hpp"

namespace shooters_edge::net {

void browse_game(ge::serverlist::BrowserGame& game, std::string_view game_id,
                 std::function<std::string(std::string_view)> setting) {
  const NetModule* m = net_module(game_id);
  if (m == nullptr)
    m = home_net_module();  // a game with no row of its own: the home game's servers
  if (m == nullptr || m->asks.query == nullptr) return;
  game.query = m->asks.query();
  game.routes = m->asks.routes != nullptr ? m->asks.routes() : ge::forward::RouteQuery{};
  game.filters =
      m->asks.filters != nullptr ? m->asks.filters() : std::vector<ge::serverlist::GameFilter>{};
  game.lan_first = m->asks.lan_first;
  game.lan_last = m->asks.lan_last;
  game.master_port = m->asks.master_port;
  game.shipped = asked_shipped();
  game.folder = shared_data();  // its servers folder: what every program shares, the servers met
  // A game's servers met, its hub's list and its favourites are its module's, whoever plays them.
  game.id = game.hub_game = m->id;
  game.words.plain = m->asks.plain != nullptr ? m->asks.plain : [](std::string_view text) {
    return ge::classic::plain_text(text);
  };
  // The ruleset a player must keep to and does not yet, said before a join is refused for it.
  game.needs = [setting = std::move(setting)](const ge::net::ServerInfo& info) {
    std::vector<std::string> out;
    for (const auto& [key, value] : info.keys)
      if (key == "ruleset" && !value.empty() && value != "any" && value != "default" &&
          value != setting("ruleset"))
        out.push_back("ruleset " + value);
    return out;
  };
  // Joined as a spectator by the fastest route found (the browser's own command).
  game.watch = [ok = m->asks.watchable](const ge::net::ServerInfo& info,
                                        const ge::net::Address& address) {
    return ok != nullptr && ok(info) ? "observebr " + ge::net::to_string(address) : std::string();
  };
}

void browse_for(menu::ServersPage& page, std::string_view game_id, const std::string* basedir) {
  const NetModule* home = home_net_module();
  if (basedir != nullptr && home != nullptr && home->asks.install_masters != nullptr)
    page.game.masters = home->asks.install_masters(*basedir);
  browse_game(page.game, game_id, [&page](std::string_view name) { return page.setting(name); });
}

}  // namespace shooters_edge::net
