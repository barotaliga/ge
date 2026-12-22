// Quake III Arena's dedicated server, the parts its files share (q3_dedicated.hpp): the core's
// rules, the match log, the served game's state and a line run as the console runs one. Not part
// of the public API.
//
// ge:summary Quake III Arena's dedicated server: the game's state and helpers q3_dedicated*.cpp
// ge:summary share
// ge:keywords q3 dedicated server-game match-log run-line
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#pragma once

#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_pov_record.hpp"
#include "shooters_edge/q3/net/q3_serve_tv.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <ctime>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/md4.hpp"
#include "console/cvar.hpp"
#include "gen3/lines.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "net/tunnel.hpp"
#include "net/udp_socket.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/hot_append.hpp"
#include "shooters_edge/client/installs.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/net/live_settings.hpp"
#include "shooters_edge/net/map_repo_host.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/rules_settings.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_serve_bots.hpp"
#include "shooters_edge/q3/net/q3_serve_level.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"
#include "shooters_edge/q3/server/q3_vm_words.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::net {
namespace detail::q3_dedicated {
namespace gc = ge::classic;
namespace gs = ge::server;
namespace con = ge::console;
namespace sv = shooters_edge::server;

constexpr int64_t kPassUs = 5000;  // the core's frame: how often the port is read
inline bool ship_masters = false;  // q3_ship_masters: sv_master1..3 default to the community's
constexpr const char* kFirstMap = "q3dm1";

// What the core registers for this game: who may join. The rules' own settings are the game's
// (`Game::cvars`), set through its console.
constexpr gs::GameRule kRules[] = {
    {"sv_protocol", kProtocolHelp, "hybrid", kProtocolValues},
    shooters_edge::client::kHotRules[0],
    {"sv_packrules", sv::kPackRulesHelp, "0", sv::kPackRulesValues, false},
    {"cheats", "Whether the first map is served with the cheats on, as devmap serves one.", nullptr,
     "0: no cheats (the default); 1: cheats, set at start", false, "devmap sv_cheats"},
};

// The match log kept as a file (g_log under the base folder; "" keeps none), each write pushed
// to the disk at once when g_logsync is on.
struct MatchLog {
  std::string name = "games.log";
  std::string folder;  // where it is written: the root's base folder
  std::string open;    // the path `file` is open on
  std::ofstream file;
  const sv::Q3Game* of = nullptr;  // the match `at` counts in
  size_t at = 0;                   // how much of its log is written
  bool sync = false;
};

struct Game {
  con::Cvars cvars{true};
  gc::content::SearchPath files;
  const gc::content::Profile* content = nullptr;
  Q3Serve serve;
  Q3ServeConfig config;
  gs::ServerConfig told;  // the console's settings as last taken (`configured`)
  std::unique_ptr<Q3ServeLevel> level;
  ge::net::Transport idle;  // an offline game's port: nothing comes, nothing leaves
  bool open = false;
  int32_t fps = 20;
  std::vector<std::string> rotation;  // sv_maprotation's maps, after the first
  size_t rotation_at = 0;
  std::string first_map;
  std::vector<std::string> said;          // the console's lines the core has not printed yet
  std::string fault_told;                 // the rules' fault the core was told of
  std::string masters[5];                 // sv_master1..5: "host[:port]" each, "" none
  std::string masters_read;               // the five as last resolved
  std::vector<std::string> master_names;  // each resolved one's name, beside `beats.masters`
  ge::gen3::Beats beats;
  int32_t max_rate = 0;     // sv_maxrate
  bool pure = true;         // sv_pure, from the next map
  bool listed = true;       // sv_public: the masters told it is up
  bool sends = false;       // sv_allowdownload
  bool lan_unpaced = true;  // sv_lanforcerate
  bool flood_protect = true;
  bool remix = false, remix_packs = true;  // cr_enabled, cr_expansions (`installs` below)
  // sv_minping, sv_maxping (ms); sv_timeout, sv_zombietime, sv_reconnectlimit (s); sv_floodprotect
  int32_t min_ping = 0, max_ping = 0, timeout_s = 200, zombie_s = 2, reconnect_s = 3;
  bool beat_asked = false;     // `heartbeat`: the masters told at the next pass
  bool kill = false;           // sv_killserver: everyone is let go at the next pass
  bool single_player = false;  // ui_singlePlayerActive: no challenge and no info ask answered
  // sv_mapstart: the lines run once a match a `map` line (or the server's start) began is up, the
  // bots a hosting page seats by name; due from that line until the level's first pass.
  std::string map_start;
  bool map_start_due = false;
  bool show_packets = false, show_drop = false;  // showpackets, showdrop
  int32_t pad_packets = 0;                       // sv_padpackets
  bool pure_said = false;  // the console was told why the packs are not checked
  bool closing = false;    // the line a match's end runs is being run: a map it names is the next
  int32_t reserved = 0;    // sv_privateclients
  std::string reserved_password;  // sv_privatepassword
  std::string keywords;           // sv_keywords
  // Classic remix (`cr_enabled`): the installs of the games whose maps are played when this game's
  // files hold none by the name (`fs_basedir_q1`, `fs_basedir_q2`), with their mission packs' maps
  // while `cr_expansions`.
  std::string installs[2];
  std::string mod;  // the mod folder ("" the base game alone)
  // The map packs levels were played out of, by the alias clients fetch them under
  // (q3_packs.hpp `ge::gen3::map_pack_alias`, ".pk3" on): kept while the server runs, since a pack
  // going down to a client is sent from these bytes; replaced only when the pack itself changed.
  std::vector<std::pair<std::string, std::vector<uint8_t>>> map_packs;
  int64_t clock_us = 0;  // an offline game's
  uint64_t maps_served = 0;
  // The broadcast (q3_serve_tv.hpp): written through the core's hooks, which hold the game
  // const, so it is reached by pointers (`serve_ptr` is `&serve`).
  std::unique_ptr<Q3ServeTv> tv = std::make_unique<Q3ServeTv>();
  Q3Serve* serve_ptr = &serve;
  bool reported = false;  // this match's report was handed to the core
  MatchLog log;
  // The server's own bots (q3_serve_bots.hpp), on the server's own rules only: a mod's compiled
  // rules seat theirs themselves.
  Q3ServeBots bots;
  bool own_bots = false;
  Q3PovRecorder pov;              // sv_demo_pov: every player's own recording (q3_pov_record.hpp)
  std::vector<std::string> read;  // the files the rules read since the level began (its packs)
  // THE MAP REPOSITORIES (sv_map_repo, net/map_repo_host.hpp): a map asked for that the server
  // lacks is fetched first, the match going on; `repo_then` runs the change again once it is in.
  // `repo_told` is what clients are told (the system info's `sv_mapRepo`); `now_s` the last pass's.
  ge::shooter::MapRepoHost repo;
  ge::shooter::MapRepoIndex repo_index;
  std::string repo_told;
  std::function<void(Game&)> repo_then;
  double now_s = 0;
};

// The games whose maps are played beside this one's while classic remix is on.
std::vector<client::KnownGame> other_games(const Game& g);

// The game's files as the rules and their bots read them, each name read kept for the level's
// packs (`tell_packs`). While classic remix is on, a map file they lack is the other game's that
// `map` finds: the bots build their bot map from it.
inline std::function<bool(std::string_view, std::string&)> recorded_reader(Game& g) {
  return [&g, files = gc::content::file_reader(g.files)](std::string_view name, std::string& out) {
    if (!files(name, out)) {
      std::vector<uint8_t> other;
      if (!g.remix || !name.starts_with("maps/") || !name.ends_with(".bsp") ||
          !client::find_other_map(other_games(g), g.remix_packs,
                                  std::string(name.substr(5, name.size() - 9)), other))
        return false;
      out.assign(other.begin(), other.end());
      return true;
    }
    if (std::find(g.read.begin(), g.read.end(), name) == g.read.end()) g.read.emplace_back(name);
    return true;
  };
}

inline Game& of(void* g) { return *static_cast<Game*>(g); }
inline const Game& of(const void* g) { return *static_cast<const Game*>(g); }

constexpr int32_t kClockEndMs = 0x70000000;  // about 21 days

bool run_own(Game& g, std::string_view line);
bool console_line(void* game, const std::string& line);
bool configured(void* game, const gs::ServerConfig& c, std::string& error);
bool bot_in(const Game& g, int n);
bool drop_bot(Game& g, int n, const char* why = "was kicked");
void say_lines(Game& g, std::string_view text);
std::unique_ptr<Q3ServeLevel> read_map(const Game& g, const std::string& name, std::string& why);
void tell_packs(Game& g, const std::string& map);
bool serve_level(Game& g, std::unique_ptr<Q3ServeLevel> fresh);
bool repo_waits(Game& g, const std::string& name, std::function<void(Game&)> then);
void repo_step(Game& g);
std::span<const gs::GameRule> all_rules();
std::string text_of(const Game& g, std::string_view name);
// The server's own settings (q3_dedicated_settings.cpp) bound to `g`, the rules' being bound.
void bind_server_settings(Game& g);
void next_map(Game& g);
void empty_server(Game& g, const std::string& told);
bool open_on(Game& g, ge::net::Transport& port, std::string& error);
void* create(const gs::ServerConfig& c, std::string& error);
void destroy(void* g);
void drain(Game& g);
void pass(Game& g, int64_t now_us);
bool serve(void* game, ge::net::Transport& port, std::string& error);
void frame(void* game);
int seated(const void* game);
void rest(void* game, bool resting);
void maps(const void* game, std::vector<std::string>& out);

// A line as the console runs one (gen3/lines.hpp): each command the server's own to run is run,
// each other one goes to `other`. The line a match's end runs is the next map's.
template <class Other>
void run_line(Game& g, std::string_view line, Other&& other) {
  std::vector<std::string> words;
  ge::gen3::line_words(line, words);
  if (words.size() == 2 && ge::gen3::same_word(words[0], "vstr") &&
      ge::gen3::same_word(words[1], "nextmap")) {
    next_map(g);
    return;
  }
  const bool ended = ge::gen3::run_line(
      line, [&g](std::string_view name) { return text_of(g, name); },
      [&](std::string_view one) {
        if (!run_own(g, one)) other(one);
      });
  if (!ended)
    g.said.push_back("The line \"" + std::string(line) +
                     "\" runs itself without end. What was left of it was dropped.");
}

}  // namespace detail::q3_dedicated

}  // namespace shooters_edge::net
