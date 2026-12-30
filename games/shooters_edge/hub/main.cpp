// SHOOTER'S EDGE'S HUB: the engine's hub (engine/hub, docs/hub.md) with the game's words: its
// protocol, its modes in the order its community ranks them, frags as the score, and the classic
// status query, so `--browse-master` lists the classic servers already running
// (engine/hub/browse.hpp), each live match's card its map's still under its board in the game's
// own charset (hub/cards.hpp, hub/still.hpp; --content), its pages in the game's own look
// (hub/looks.hpp), and each demo's content pack names only
// the files the demo draws from (client/demo_content.hpp), and a map played in the page its own
// (client/play_content.hpp: the Play page). Built as `sehub` at the build's root by `ge_add_hub`;
// `--help` lists its flags, and hub.cfg sets them (engine/hub/config.hpp; `make run:hub`). A
// browsed server's match that a relay of the community's streams is watched through a `setv` the
// hub starts beside it (`relay_args`; engine/hub/relays.hpp). The relays' recordings are listed by
// what their names say (hub/relay_names.hpp), and a map the packs lack is fetched from the game's
// web map sources (`hub_map_backends_<game>`; hub/map_fetch.hpp).
//
// ITS GAMES AND THIS MACHINE (`hub_games`, `hub_servers local`, `hub_demos local`): Quake (and
// QuakeWorld), Quake II and Quake III Arena, a server's by its record's `*game`, a demo's by its
// header's `variant` (else its recording's format); the ports a match hosted from the window, or a
// dedicated server, listens on here; and the window's data folder, where a player's recordings
// land, each one packed into a replay file as the demo master packs it (client/demo_v2.hpp).
//
// voice: agent (a command-line tool's main: its errors are for whoever runs the hub)
//
// ge:summary Shooter's Edge's hub binary: the engine's hub with the game's modes and words
// ge:keywords shooters-edge hub hubspec modes frags website server-list classic browse play
// ge:skill net
// ge:test tests/hub_api_test.cpp
#include <cstdio>
#include <string>
#include <vector>

#include "gamecli/gamecli.hpp"
#include "hub/archive.hpp"

#include "hub/card.hpp"
#include "hub/main.hpp"
#include "hub/relays.hpp"
#include "net/packet.hpp"
#include "shooters_edge/client/data_folders.hpp"
#include "shooters_edge/client/demo_content.hpp"
#include "shooters_edge/client/demo_v2.hpp"
#include "shooters_edge/client/installs.hpp"
#include "shooters_edge/client/play_content.hpp"
#include "shooters_edge/client/settings.hpp"
#include "shooters_edge/client/take_in.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/looks.hpp"
#include "shooters_edge/hub/map_fetch.hpp"
#include "shooters_edge/hub/relay_names.hpp"
#include "shooters_edge/hub/settings.hpp"
#include "shooters_edge/hub/watch.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/net/tally.hpp"
#if defined(SE_HUB_STILLS)
#include "shooters_edge/hub/still.hpp"
#endif

namespace {

// The game a recording's file ending says made it ("" not one of theirs); a ".gz" after it read
// through.
std::string game_of_name(std::string_view name) {
  if (name.size() > 3 && name.substr(name.size() - 3) == ".gz") name.remove_suffix(3);
  const size_t dot = name.rfind('.');
  const std::string_view end = dot == std::string_view::npos ? "" : name.substr(dot);
  if (end == ".dem" || end == ".qwd" || end == ".mvd") return "q1";
  if (end == ".dm2" || end == ".mvd2") return "q2";
  if (end == ".dm_68" || end == ".dm_67" || end == ".dm_66") return "q3";
  return "";
}

shooters_edge::client::DataFolders data_folders() {
  return shooters_edge::client::open_folders(
      "", ge::gamecli::prefs_dir("gameengine2", "shooters_edge"), {});
}

// The masters the home game's install names, the install the window would play it from.
std::vector<std::string> known_masters() {
  namespace cl = shooters_edge::client;
  const cl::DataFolders folders = data_folders();
  cl::BaseGame base = cl::read_base_game(cl::series_settings_files(folders.root, ""), {});
  cl::settle_installs(base, folders, {});
  const shooters_edge::net::NetModule* home = shooters_edge::net::home_net_module();
  const std::string dir = base.dir(home->id);
  return dir.empty() ? std::vector<std::string>() : home->asks.install_masters(dir);
}

ge::hub::HubSpec spec() {
  ge::hub::HubSpec s;
  s.game = "Shooter's Edge";
  s.id = "shooters_edge";
  s.protocol = ge::net::protocol_id("shooters_edge", 1);
  s.modes = {{"4on4", 9}, {"2on2", 8}, {"1on1", 7}, {"ctf", 6},
             {"coop", 5}, {"race", 4}, {"ffa", 3}};
  s.score = "frags";
  // The aim spread (shooter/aim_spread.hpp): thousandths in the report, read as a half-box.
  s.columns = {{shooters_edge::net::kAimSpreadColumn, "aim spread", 1000, 2,
                "Aim spread: how far a player's shots stray over the players they hit, edge to "
                "edge 1. A hand reads 0.6 to 0.8; near 0 every shot sits on one point."}};
  s.look = "arena";
  s.http_port = 28080;
  // The classic servers already out there: the home game's (the first SE_GAMES names).
  s.browse = shooters_edge::hub::hub_browse_query();
  // The masters every program shares: the player's servers folder, those the home game ships, and
  // those its install names, as the window's JOIN A GAME asks them.
  s.data_folder = [] { return data_folders().root; };
  s.shipped = shooters_edge::net::shipped_masters();
  if (const shooters_edge::net::NetModule* home = shooters_edge::net::home_net_module();
      home != nullptr) {
    s.browse_game = home->id;
    if (home->asks.install_masters != nullptr) s.known_masters = known_masters;
  }
  // A browsed server's match on a relay of the community's (engine/hub/relays.hpp): `setv`
  // takes the relay's stream and broadcasts it on our TV wire and to browsers, as the match of
  // that server (q1/net/qw_relay_web.hpp). No delay of its own: the relay holds the match back.
  s.relay_program = "setv";
  // A server no relay carries is watched by `setv` itself, a spectator on it (hub/watch.hpp).
  // It is asked for the server's map, which the hub's folders and web sources hold.
  static shooters_edge::hub::WatchMapPlaces watch_maps;
  s.relay_args = [](const ge::hub::RelayAsk& ask) {
    return shooters_edge::hub::relay_args(ask, watch_maps);
  };
  s.watch_server = shooters_edge::hub::hub_watches;
  s.demo_files = shooters_edge::client::demo_files;
  s.file_needs_in = shooters_edge::client::content_needs;
  // Playing a map in the page: what a match on it draws from (client/play_content.hpp).
  s.map_files = [](std::string_view map, const ge::vfs::SearchPath& files,
                   std::vector<std::string>& names, std::string& error) {
    shooters_edge::client::SearchPath sp;
    sp.vfs = files;
    shooters_edge::client::ListenOptions opt;
    shooters_edge::net::home_listen(opt);
    return shooters_edge::client::play_files(sp, map, opt, names, error);
  };
  s.map_shown = shooters_edge::client::map_playable;
  shooters_edge::hub::fill_page_settings(s);
  // The match cards (hub/cards.hpp): each match drawn over its map's intermission view, its board
  // in its game's own charset; the stills drawn where the GPU is built (hub/still.hpp).
  s.stills.game_of = shooters_edge::hub::hub_game_of;
  s.stills.look = [](std::string_view content, std::string_view game, ge::hub::CardLook& out) {
    if (game.empty()) return false;  // a server of no game told: a card with no board
    std::string error;
    if (shooters_edge::hub::hub_card_look(content, game, out, error)) return true;
    std::fprintf(stderr, "sehub: no board for %.*s: %s; next: check --content=%.*s/%.*s\n",
                 int(game.size()), game.data(), error.c_str(), int(content.size()), content.data(),
                 int(game.size()), game.data());
    return false;
  };
  // Each game's own look on the pages (hub/looks.hpp). A game with no row wears none.
  s.stills.skin = [](std::string_view content, std::string_view game, ge::hub::GameSkin& out) {
    if (shooters_edge::hub::hub_look(game) == nullptr) return false;
    std::string error;
    if (shooters_edge::hub::hub_skin(content, game, out, error)) return true;
    std::fprintf(stderr, "sehub: %.*s has the plain pages: %s; next: check --content=%.*s/%.*s\n",
                 int(game.size()), game.data(), error.c_str(), int(content.size()), content.data(),
                 int(game.size()), game.data());
    return false;
  };
  s.stills.board = shooters_edge::hub::hub_board;
  s.stills.also_read = shooters_edge::hub::hub_also_reads;
#if defined(SE_HUB_STILLS)
  s.stills.key = shooters_edge::hub::still_key;
  s.stills.render = [](std::string_view content, std::string_view game, std::string_view map,
                       int width, int height, ge::hub::CardPicture& out, std::string& error) {
    out.width = width;
    out.height = height;
    return shooters_edge::hub::draw_still(content, game, map, width, height, out.rgba, error);
  };
#endif
  // The games it shows (hub_games) and which each server and demo is of.
  s.games = {"q1", "q2", "q3"};
  s.game_of = shooters_edge::hub::hub_game_of;
  s.demo_game = [](const ge::hub::DemoRow& r) -> std::string {
    // The recording's own word for its game, else its format's: Quake II's and Quake III
    // Arena's name theirs, QuakeWorld's multiview is Quake's; any other is of no game told ("").
    if (!r.variant.empty()) return r.variant;
    if (r.format == "q2" || r.format == "q3") return r.format;
    return r.format == "multiview" ? std::string("q1") : std::string();
  };
  // This machine: a hosted match's and a dedicated server's ports (QuakeWorld's six, Quake II's,
  // Quake III Arena's), and the window's data folder, where a player's recordings land.
  s.local_servers = "127.0.0.1:27500-27505 127.0.0.1:27910 127.0.0.1:27960";
  s.local_demos = [] {
    std::vector<std::string> out;
    const std::string data = ge::gamecli::prefs_dir("gameengine2", "shooters_edge");
    if (!data.empty()) out.push_back(data);
    // The folders the player chose instead (fs_data, fs_data_game).
    const shooters_edge::client::DataFolders f = data_folders();
    if (f.root != f.library && !f.root.empty()) out.push_back(f.root);
    for (const auto& [id, dir] : f.games)
      if (!shooters_edge::client::inside(dir, f.root)) out.push_back(dir);
    return out;
  };
  s.demo_endings = {".dem", ".qwd", ".mvd", ".dm2", ".mvd2", ".dm_68", ".dm_67", ".dm_66"};
  s.demo_pack = [](std::string_view name, std::span<const uint8_t> recording,
                   std::vector<uint8_t>& out, std::string& error) {
    shooters_edge::client::DemoPackOptions o;
    if (const std::string g = game_of_name(name); !g.empty()) o.meta.emplace_back("variant", g);
    return shooters_edge::client::pack_demo(recording, out, error, o);
  };
  // The community relays' recordings by their names (QuakeWorld's naming).
  s.relay_demo = shooters_edge::hub::relay_demo_name;
  // Maps the packs lack, from each game's web map sources: one fetcher for the hub's life.
  static shooters_edge::hub::MapFetcher fetcher;
  s.map_backends = [](std::string_view game, std::string_view text, const std::string& dir,
                      std::string& error) {
    shooters_edge::hub::watch_map_places(watch_maps, game, text, dir);
    return shooters_edge::hub::map_fetch_add(fetcher, game, text, dir, error);
  };
  s.map_wanted = [](std::string_view game, std::string_view map) {
    return shooters_edge::hub::map_fetch_want(fetcher, game, map, fetcher.now_us);
  };
  s.map_step = [](int64_t now_us) { shooters_edge::hub::map_fetch_step(fetcher, now_us); };
  return s;
}

}  // namespace

int main(int argc, char** argv) { return ge::hub::hub_main(argc, argv, spec()); }
