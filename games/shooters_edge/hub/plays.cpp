// The hub's row for every game built in (plays.hpp).
//
// ge:summary Each game module's hub row filled: queries marked by game, masters, files, maps
// ge:keywords hub_plays hub_browse_query hub-game
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_plays_test.cpp
#include "shooters_edge/hub/plays.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/client/content/play_content.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/enhancer.hpp"
#include "shooters_edge/hub/installs.hpp"
#include "shooters_edge/hub/looks.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/tally.hpp"
#include "shooters_edge/net/tv_seat.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::hub {

namespace {

namespace pf = shooters_edge::profiles;
namespace cl = shooters_edge::client;

using ReadStatus = bool (*)(const uint8_t*, size_t, ge::net::ServerInfo&);

const std::string* key_of(const ge::net::ServerInfo& info, std::string_view key) {
  for (const auto& [k, v] : info.keys)
    if (k == key) return &v;
  return nullptr;
}

// The mode the hub files a server's match under, one of its filters' words where it is one of
// them. A server that names no mode may still say it plays a duel: by the recording it is making
// (QuakeWorld's match mod, "duel_anna_vs_bo[dm6]...") or as its match's type (Quake II's).
std::string hub_mode(const ge::net::ServerInfo& info) {
  if (const std::string* said = key_of(info, "mode"); said == nullptr || said->empty()) {
    const std::string* demo = key_of(info, "serverdemo");
    const std::string* type = key_of(info, "match_type");
    if ((demo != nullptr && demo->starts_with("duel_")) || (type != nullptr && *type == "Duel"))
      return "1on1";
  }
  return net::board_mode(info.mode, info.max_players);
}

// A query's reader is a plain function and carries nothing, so each place in the modules' table
// has one of its own, which asks that place's module.
template <size_t At>
bool read_as(const uint8_t* data, size_t size, ge::net::ServerInfo& out) {
  const net::NetModule* m = net::net_modules()[At];
  if (!m->asks.query().read_status(data, size, out)) return false;
  out.mode = hub_mode(out);
  net::mark_tv_seats(out);  // the hub's own TV watches; it is no player
  for (const auto& [k, v] : out.keys)
    if (k == "*game" && pf::find_game(v) != nullptr) return true;
  out.keys.insert(out.keys.begin(), {"*game", m->id});
  return true;
}

constexpr size_t kMostGames = 16;

template <size_t... At>
constexpr std::array<ReadStatus, sizeof...(At)> readers(std::index_sequence<At...>) {
  return {&read_as<At>...};
}
constexpr std::array<ReadStatus, kMostGames> kReaders =
    readers(std::make_index_sequence<kMostGames>{});

bool open_game(const net::NetModule& m, std::string_view content, ge::vfs::SearchPath& out,
               std::string& error) {
  const std::string name = m.name;
  SearchPath files;
  std::string why;
  if (!open_hub_content(content, m.id, files, why)) {
    error = hub_install(content, m.id).empty()
                ? "This hub has no copy of " + name + ". Whoever runs it can add the game's " +
                      "folder in Shooter's Edge, under GAMES in the menu, and start the hub again."
                : "This hub's copy of " + name + " could not be read.";
    return false;
  }
  add_hub_modes(content, m.id, files);
  enhance_shown(content, m.id);  // the hub opens every game as it starts, and so upscales each
  out = std::move(files.vfs);
  return true;
}

// The folders of its install `open_game` mounts, lowest first, as a visitor's own copy has them.
std::vector<std::string> pack_folders(std::string_view id) {
  const ge::classic::content::Profile& row = pf::content_of(*pf::find_game(id));
  const HubLook* look = hub_look(id);
  std::vector<std::string> out;
  for (const std::string_view folder : {row.base_dir, row.multiplayer_dir,
                                        look != nullptr ? look->mode_folder : std::string_view{}})
    if (!folder.empty() && std::find(out.begin(), out.end(), folder) == out.end())
      out.emplace_back(folder);
  return out;
}

}  // namespace

ge::net::ServerQuery hub_browse_query(std::string_view id) {
  const std::span<const net::NetModule* const> all = net::net_modules();
  for (size_t i = 0; i < all.size() && i < kMostGames; i++) {
    if (id != all[i]->id || all[i]->asks.query == nullptr) continue;
    ge::net::ServerQuery q = all[i]->asks.query();
    if (q.read_status != nullptr) q.read_status = kReaders[i];
    return q;
  }
  return {};
}

std::vector<ge::hub::HubGame> hub_plays() {
  std::vector<ge::hub::HubGame> out;
  for (const net::NetModule* m : net::net_modules()) {
    if (m->asks.query == nullptr || pf::find_game(m->id) == nullptr) continue;
    ge::hub::HubGame g;
    g.id = m->id;
    g.name = m->name;
    g.browse = hub_browse_query(m->id);
    g.own_folders = pack_folders(m->id);
    g.popular_maps.assign(m->popular_maps.begin(), m->popular_maps.end());
    g.built_in_maps.assign(m->built_in_maps.begin(), m->built_in_maps.end());
    if (m->asks.install_masters != nullptr)
      g.known_masters = [m] {
        const std::string dir = hub_games_loaded().dir(m->id);
        return dir.empty() ? std::vector<std::string>() : m->asks.install_masters(dir);
      };
    g.open = [m](std::string_view content, ge::vfs::SearchPath& files, std::string& error) {
      return open_game(*m, content, files, error);
    };
    g.map_files = [m](std::string_view map, const ge::vfs::SearchPath& packs,
                      std::vector<std::string>& names, std::string& error) {
      cl::SearchPath files;
      files.vfs = packs;
      const cl::GameAdapter& game = cl::adapter_of(m->id);
      return m->listen.options != nullptr
                 ? cl::play_files(files, map, net::game_listen_options(m->id), names, error, game)
                 : cl::watch_files(files, map, names, error, game);
    };
    // The Play page plays a map on the game's own listen server: a game with none is only watched.
    g.played_in_page = m->listen.options != nullptr;
    if (g.played_in_page)
      g.map_shown = cl::map_playable;
    else
      g.map_shown = [](std::string_view) { return false; };
    out.push_back(std::move(g));
  }
  return out;
}

}  // namespace shooters_edge::hub
