// ge:summary What the hub starts setv with to show a match in the page (watch.hpp)
// ge:keywords hub watch relay_args hub_watches direct match-of web-port
// ge:skill net
// ge:test tests/shooters_edge_hub_watch_test.cpp
#include "shooters_edge/hub/watch.hpp"

#include <filesystem>

#include "net/address.hpp"
#include "net/server_list.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/installs.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::hub {

namespace gn = ge::net;

void watch_map_places(WatchMapPlaces& p, std::string_view game, std::string_view sources,
                      const std::string& fetched_dir) {
  const net::NetModule* home = net::home_net_module();
  if (home == nullptr || game != home->id) return;
  const std::string packs = std::filesystem::path(fetched_dir).parent_path().string();
  p.folders = {fetched_dir};
  if (!packs.empty()) p.folders.push_back(packs);
  p.sources = sources;
}

std::vector<std::string> relay_args(const ge::hub::RelayAsk& ask, const WatchMapPlaces& maps) {
  const net::NetModule* game =
      ask.game.empty() ? net::home_net_module() : net::net_module(ask.game);
  if (game == nullptr) return {};
  std::vector<std::string> args = {"+set", "fs_basegame", game->id,
                                   "--port=" + std::to_string(ask.port),
                                   "--web=" + std::to_string(ask.web_port)};
  if (ask.direct) {
    if (!game->tv_watch_web) return {};
    args.push_back("--watch=" + gn::to_string(ask.server));
    // A server that checks files lets nobody watch who has not shown it the same ones.
    if (const std::string folder = hub_opened(game->id); !folder.empty())
      args.push_back("--content=" + folder);
    // The places are the home game's (watch_map_places): another game's maps are not in them.
    if (game == net::home_net_module()) {
      for (const std::string& folder : maps.folders) args.push_back("--maps=" + folder);
      if (!maps.sources.empty()) args.push_back("--map-sources=" + maps.sources);
    }
  } else {
    args.push_back("--server=" + gn::relay_place(ask.relay));
    args.push_back("--stream=" + ask.relay.id);
    args.push_back("--match-of=" + gn::to_string(ask.server));
    args.push_back("--delay=0");
    args.push_back("--name=" + (ask.relay.title.empty() ? std::string("relay") : ask.relay.title));
  }
  if (!ask.master.empty()) args.push_back("--master=" + ask.master);
  return args;
}

bool hub_watches(const gn::Status& s) {
  const net::NetModule* game = net::net_module(hub_game_of(s));
  return game != nullptr && game->tv_watch_web && !s.locked;
}

}  // namespace shooters_edge::hub
