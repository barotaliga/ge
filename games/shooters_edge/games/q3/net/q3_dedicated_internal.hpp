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

#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_pov_record.hpp"
#include "shooters_edge/games/q3/net/q3_serve_tv.hpp"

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

#include "bsp/md4.hpp"
#include "console/cvar.hpp"
#include "gen3/lines.hpp"
#include "gen3/map_line.hpp"
#include "gen3/masters.hpp"
#include "gen3/match_log.hpp"
#include "gen3/oob.hpp"
#include "gen3/server_desk.hpp"
#include "gen3/server_names.hpp"
#include "gen3/server_settings.hpp"
#include "gen3/text.hpp"
#include "gen3/vm_words.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "net/tunnel.hpp"
#include "net/udp_socket.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/demos/hot_append.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_bots.hpp"
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/net/gen3_file_words.hpp"
#include "shooters_edge/net/gen3_packs_told.hpp"
#include "shooters_edge/net/live_settings.hpp"
#include "shooters_edge/net/map_repo_host.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/rules_settings.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/messages.hpp"

namespace shooters_edge::net {
namespace detail::q3_dedicated {
namespace gc = ge::classic;
namespace gs = ge::server;
namespace con = ge::console;
namespace sv = shooters_edge::server;

constexpr int64_t kPassUs = 5000;  // the core's frame: how often the port is read
inline bool ship_masters = false;  // q3_ship_masters: sv_master1..3 default to the community's
constexpr const char* kFirstMap = "q3dm1";
// The games whose maps classic remix plays here, in `Game::installs`' order.
inline constexpr std::string_view kRemixInstalls[] = {"q1", "q2", "rtcw"};

// What the core registers for this game: who may join. The rules' own settings are the game's
// (`Game::cvars`), set through its console.
constexpr gs::GameRule kRules[] = {
    {"sv_protocol", kProtocolHelp, "hybrid", kProtocolValues},
    shooters_edge::client::kHotRules[0],
    {"sv_packrules", sv::kPackRulesHelp, "0", sv::kPackRulesValues, false},
    {"cheats", "Whether the first map is served with the cheats on, as devmap serves one.", nullptr,
     "0: no cheats (the default); 1: cheats, set at start", false, "devmap sv_cheats"},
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
  ge::gen3::ServerSettings set;    // the server's own settings (gen3/server_settings.hpp)
  ge::gen3::ServerDesk desk;       // what its console answers (gen3/server_desk.hpp)
  ge::gen3::MapRotation rotation;  // sv_maprotation's maps, after the first
  std::string first_map;
  std::vector<std::string> said;            // the console's lines the core has not printed yet
  std::string told_part;                    // a line to everyone, not finished yet (console_told)
  std::string fault_told;                   // the rules' fault the core was told of
  ge::gen3::ToldMasters masters;            // gen3/masters.hpp
  std::vector<std::string> shared_masters;  // told beside sv_master1...: the servers folder's
  // `cr_items`, `cr_physics` and `cr_player_collision`: the remix's words for `sv_wear`,
  // `sv_physics` and `sv_body`, and `cr_grapple` and `cr_techs` for `sv_grapple` and `sv_techs`,
  // which they set while `cr_enabled` is on (`take_remix_words`).
  std::string remix_words[5], remix_worn[5];
  std::string remix_said;  // the remix and installs the console was last told of (`tell_remix`)
  bool remix = false, remix_packs = true;  // cr_enabled, cr_expansions (`installs` below)
  bool single_player = false;  // ui_singlePlayerActive: no challenge and no info ask answered
  // `set.map_start` is due from the line that began a match until the level's first pass.
  bool map_start_due = false;
  bool closing = false;  // the line a match's end runs is being run: a map it names is the next
  // Classic remix (`cr_enabled`): the installs of the games whose maps are played when this game's
  // files hold none by the name (`kRemixInstalls`: `fs_basedir_q1` and its like), with their
  // mission packs' maps while `cr_expansions`.
  std::string installs[std::size(kRemixInstalls)];
  std::string mod;       // the mod folder ("" the base game alone)
  ToldPacks told_packs;  // the packs clients are told and sent (net/gen3_packs_told.hpp)
  int64_t clock_us = 0;  // an offline game's
  uint64_t maps_served = 0;
  // The broadcast (q3_serve_tv.hpp): written through the core's hooks, which hold the game
  // const, so it is reached by pointers (`serve_ptr` is `&serve`).
  std::unique_ptr<Q3ServeTv> tv = std::make_unique<Q3ServeTv>();
  Q3Serve* serve_ptr = &serve;
  bool reported = false;  // this match's report was handed to the core
  ge::gen3::MatchLog log;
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
void take_remix_words(Game& g, bool in_map = false);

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
// What this game's server settings start from, and all of them (q3_dedicated_settings.cpp) bound
// to `g`, the rules' being bound.
ge::gen3::ServerDefaults server_defaults();
void bind_server_settings(Game& g);
void next_map(Game& g);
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
