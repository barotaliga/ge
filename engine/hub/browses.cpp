// Every game's servers browsed side by side, defined (browses.hpp).
//
// ge:summary Every game's browse defined: words to addresses, a socket each, the lines
// ge:keywords hub browse browses several-games per-game socket
// ge:skill net
// ge:test tests/hub_browses_test.cpp
#include "hub/browses.hpp"

#include <algorithm>
#include <utility>

#include "net/udp_socket.hpp"

namespace ge::hub {

namespace gn = ge::net;

bool browses_open(Browses& b, const HubSpec& spec, const HubOptions& o,
                  const std::vector<std::string>& shown, int max_nodes, const gn::Address& at,
                  int64_t now_us, std::vector<std::string>& lines, std::string& error) {
  browses_close(b);
  const std::vector<HubGame> plays = hub_plays(spec);
  for (const auto& [id, words] : o.browse_games) {
    if (words.masters.empty() && words.servers.empty()) continue;
    if (std::none_of(plays.begin(), plays.end(), [&](const HubGame& g) { return g.id == id; }))
      lines.push_back("hub_browse_master_" + id + " names no game this hub plays; left out");
  }
  const auto add = [&](const std::string& setting, const std::string& text,
                       std::vector<gn::Address>& into) {
    std::vector<gn::Address> more;
    for (const std::string& line : browse_words(text, more))
      lines.push_back(std::string(setting).append(": ").append(line));
    for (const gn::Address& a : more)
      if (std::find(into.begin(), into.end(), a) == into.end()) into.push_back(a);
  };
  for (size_t i = 0; i < plays.size(); i++) {
    const HubGame& g = plays[i];
    if (!shown.empty() && !g.id.empty() &&
        std::find(shown.begin(), shown.end(), g.id) == shown.end())
      continue;
    BrowseConfig c;
    c.game = g.id;
    c.ask_ours = true;
    c.refresh_us = static_cast<int64_t>(o.browse_s * 1e6);
    if (i == 0) {  // the settings that name no game are the first one's
      add("hub_browse_master", o.browse_masters, c.masters);
      add("hub_browse_server", o.browse_servers, c.servers);
    }
    if (const auto own = o.browse_games.find(g.id); own != o.browse_games.end()) {
      add("hub_browse_master_" + g.id, own->second.masters, c.masters);
      add("hub_browse_server_" + g.id, own->second.servers, c.servers);
    }
    if (c.masters.empty() && c.servers.empty()) continue;
    const std::string name = g.name.empty() ? spec.game : g.name;
    if (!g.browse.status) {
      error = name +
              "'s servers have no status query of their own to browse; next: list them with "
              "--master";
      browses_close(b);
      return false;
    }
    auto one = std::make_unique<GameBrowse>();
    one->name = g.name;
    gn::Address from = asking_from(at);
    from.port = 0;
    std::string why;
    if (!gn::open_udp_transport(one->socket, from, &why)) {
      error = "cannot open the UDP socket ";
      error += name;
      error += "'s servers are browsed on: ";
      error += why;
      error += "; next: check --ip";
      browses_close(b);
      return false;
    }
    lines.push_back("browsing " + std::to_string(c.masters.size()) + " of " +
                    (g.name.empty() ? std::string("the game") : g.name) + "'s own masters and " +
                    std::to_string(c.servers.size()) + " servers named by hand");
    one->browse.into = &b.results;
    browse_init(one->browse, c, g.browse, one->socket, now_us);
    b.games.push_back(std::move(one));
  }
  for (const std::unique_ptr<GameBrowse>& g : b.games)
    g->browse.config.max_nodes = std::max(1, max_nodes / static_cast<int>(b.games.size()));
  return true;
}

void browses_update(Browses& b, Poller& p, int64_t now_us, int64_t unix_s) {
  for (const std::unique_ptr<GameBrowse>& g : b.games) {
    gn::transport_pump(g->socket, now_us);
    browse_update(g->browse, p, now_us, unix_s);
  }
}

std::vector<std::string> browses_lines(const Browses& b) {
  std::vector<std::string> out;
  out.reserve(b.games.size());
  for (const std::unique_ptr<GameBrowse>& g : b.games)
    out.push_back((g->name.empty() ? "" : g->name + " ") + browse_line(g->browse));
  return out;
}

void browses_close(Browses& b) {
  for (const std::unique_ptr<GameBrowse>& g : b.games) gn::close_transport(g->socket);
  b.games.clear();
}

}  // namespace ge::hub
