// Quake's row of the game modules' network table (net/net_module.hpp): QuakeWorld's server game,
// which the dedicated server runs; the window joined to a QuakeWorld server or to a Quake server
// of protocol 15 (q1_join.hpp: the start, the step, the user info, `user`, the net graph and its
// icon); and the match recorded on its server (its phase, the facts a file is named by, the input
// kept beside it). Its TV node and its face on the forward are q1_tv.hpp's.
//
// ge:summary Quake's row of the network module table: its server game and the window's join
// ge:keywords net-module q1 module-row server-game quake-join qwd match-facts
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/client/demos/match_name.hpp"
#include "shooters_edge/games/q1/defs/q1_hub_maps.hpp"
#include "shooters_edge/games/q1/defs/q1_masters.hpp"
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/games/q1/net/q1_tv.hpp"
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_browse.hpp"
#include "shooters_edge/games/q1/net/qw_ext.hpp"
#include "shooters_edge/games/q1/net/qw_forward.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_login.hpp"
#include "shooters_edge/games/q1/net/qw_watch.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

constexpr int kTvPort = 27900;  // the TV node's face when none is given (q1_tv.cpp's too)

void* on_new() { return new Q1Join(); }
void on_free(void* state) { delete static_cast<Q1Join*>(state); }

std::vector<uint8_t> record_tail() { return {}; }

std::string record_stopped(const std::string& path, int64_t bytes) {
  return "Recorded " + path + " (" + std::to_string(bytes / 1024) + " KiB).";
}

// `stop`'s line: the file and its size, and the player's input kept beside a plain recording.
std::string record_closed(Remote& r, const std::string& path, int64_t bytes, bool plain) {
  const long kib = std::lround(static_cast<double>(bytes) / 1024);
  std::string line = "Recorded " + path + " (" + std::to_string(kib) +
                     " KiB). Play it with playdemo " + path + ".";
  std::filesystem::path ged;
  std::string error;
  if (plain && remote_write_inputs(r, path, ged, error))
    line += " Your input is in " + ged.string() + ".";
  else if (plain)
    line += " Your input could not be kept: " + error;
  return line;
}

// The sheet our server sent: QuakeWorld's server agreed the extension bit (Quake's own protocol
// has none).
ge::server::SettingsSheet* own_sheet(Remote& r) {
  if (q1_nq(r) != nullptr) return nullptr;
  QwClientEnd& end = q1_join(r).end;
  return end.ext.has(ExtFamily::ge, kGeSettings) ? &end.sheet : nullptr;
}
// A stock QuakeWorld server's settings are read from its server info.
const std::string* sheet_info(const Remote& r) {
  return q1_nq(r) != nullptr ? nullptr : &q1_join(r).end.serverinfo;
}

// QuakeWorld's broadcasts (games/q1/net/qw_watch.hpp): a server's stream port or a TV relay.
StreamWatch& watch_of(const Remote& r) { return *static_cast<StreamWatch*>(r.watch.get()); }
bool watch_open(Remote& r, const gn::Address& to, const std::string& name,
                const std::string& password, std::string& error) {
  auto w = std::make_shared<StreamWatch>();
  if (!shooters_edge::net::watch_open(*w, to, name, password, error)) return false;
  r.watch = std::move(w);
  watch_demo(r.demo);
  return true;
}
bool watch_take(Remote& r) { return shooters_edge::net::watch_take(watch_of(r), r.demo); }
std::string watch_why(const Remote& r) { return watch_of(r).why; }
bool watch_live(const Remote& r) { return watch_of(r).state == WatchState::watching; }
void watch_close(Remote& r) { shooters_edge::net::watch_close(watch_of(r)); }

// The level kept for `record` by QuakeWorld's own recorder (Quake's protocol 15 keeps none).
std::vector<uint8_t>* level_kept(Remote& r) {
  return q1_nq(r) != nullptr ? nullptr : &q1_join(r).level.bytes;
}

std::string account_tag(const Remote& r) {
  return info_get(q1_join(r).end.serverinfo, kAccountKeyInfo);
}

bool match_phase(const Remote& r, std::string& status) {
  status = info_get(q1_join(r).end.serverinfo, "status");
  return true;
}

void match_facts(const Remote& r, client::MatchFacts& f) {
  const QwClientEnd& e = q1_join(r).end;
  for (const std::string& u : e.userinfos) {
    client::NamedPlayer p;
    p.name = info_get(u, "name");
    p.team = info_get(u, "team");
    p.spectator = !info_get(u, "*spectator").empty() && info_get(u, "*spectator") != "0";
    f.players.push_back(p);
  }
  f.me = e.playernum;
  f.spectating = e.cfg.spectator;
  f.map = r.demo.state.map;
  f.gamedir = e.gamedir.empty() ? "qw" : e.gamedir;
  const auto num = [&](const char* key, int fallback) {
    const std::string v = info_get(e.serverinfo, key);
    return v.empty() ? fallback : std::atoi(v.c_str());
  };
  f.teamplay = num("teamplay", 0);
  f.timelimit = num("timelimit", 0);
  f.fraglimit = num("fraglimit", 0);
  f.deathmatch = num("deathmatch", 1);
  f.race = !f.map.empty() && info_get(e.serverinfo, "race") == f.map;
}

std::string no_weapon_command(int) { return {}; }
void no_settings(Remote&, const std::function<std::string(const char*, const char*)>&) {}
std::string no_frame(Remote&, double, std::vector<std::string>&) { return {}; }
void no_teleporters(Remote&, const ge::bsp::Map*) {}
void no_world(Remote&, const ge::bsp::Map*) {}
// The window's listen server: QuakeWorld's matches and the coop door.
void listen(client::ListenOptions& out) { out = listen_options(); }

}  // namespace

extern const NetModule q1_net_module;
const NetModule q1_net_module{
    .id = "q1",
    .name = "Quake",
    .server_game = &qw_game,
    .scale = &qw_scale,
    .served_id = "qw",
    .served_name = "QuakeWorld",
    .tv_port = kTvPort,
    .tv_open = &q1_tv_open,
    .tv_watch_web = true,
    .port = kPortServer,
    .rcon_unjoined = "You must either be connected or set rcon_address to send rcon commands.",
    .connect_second = "Second argument to connect is ignored.",
    .record_ext = "qwd",
    .base_folder = "qw",
    .ladder = kGameFolder,  // the seats its servers offer (qw_login.cpp)
    .record_tail = &record_tail,
    .record_stopped = &record_stopped,
    .login_by_message = false,
    .stuffed_local = false,
    .proxy_chain = true,
    .rulesets = &ge::classic::qw_rulesets,
    .remote_new = &on_new,
    .remote_free = &on_free,
    .remote_start = &q1_remote_start,
    .remote_step = &q1_remote_step,
    .remote_stop = &q1_remote_stop,
    .remote_end = &q1_remote_end,
    .remote_command = &q1_remote_command,
    .remote_foot = &q1_remote_foot,
    .remote_live_mic = &q1_remote_live_mic,
    .remote_spectator = &q1_remote_spectator,
    .remote_user_info = &q1_remote_user_info,
    .weapon_command = &no_weapon_command,
    .remote_commands = &q1_remote_commands,
    .remote_settings = &no_settings,
    .remote_frame = &no_frame,
    .remote_status = &q1_remote_status,
    .remote_teleporters = &no_teleporters,
    .remote_world = &no_world,
    .asks = {.query = &qw_query,
             .routes = &qw_route_query,
             .lan_first = kLanFirstPort,
             .lan_last = kLanLastPort,
             .master_port = kQwMasterPort,
             .rcon = &pack_rcon,
             .read_rcon = &qw_read_print,
             .watchable =
                 [](const ge::net::ServerInfo& s) { return s.max_spectators > s.spectators; },
             .silent_port = kPortNetQuake,
             .install_masters = &qw_install_masters,
             .shipped = q1::kShippedMasters},
    .popular_maps = q1::kPopularMaps,
    .built_in_maps = q1::kBuiltInMaps,
    .remote_fetching = &q1_remote_fetching,
    .listen = {.options = &listen, .commands = &add_admin_commands, .seats_host = true},
    .forward = {.port = kForwardPort,
                .face_new = &q1_face_new,
                .attach = &q1_face_attach,
                .face_free = &q1_face_free,
                .counts = &q1_face_counts},
    .quirks =
        {
            .client_port = false,
            .skins_by_look = false,
            .counts_unanswered = false,
            .rules_words = false,
            .weapon_model = false,
            .net_icon = &q1_remote_trouble,
            .each_frame = &q1_remote_console,
            .account_tag = &account_tag,
            .phase = &match_phase,
            .facts = &match_facts,
            .closed_line = &record_closed,
            .level_kept = &level_kept,
            .lobby_word = &q1_lobby_word,
            .rules_word = &q1_rules_word,
            .own_sheet = &own_sheet,
            .sheet_info = &sheet_info,
            .watch_open = &watch_open,
            .watch_take = &watch_take,
            .watch_why = &watch_why,
            .watch_live = &watch_live,
            .watch_close = &watch_close,
        },
};

}  // namespace shooters_edge::net
