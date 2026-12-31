// The QuakeWorld dedicated server, the parts its files share (qw_game.hpp): the served game's
// state (`Game`) and the names its files use. Not part of the public API.
//
// ge:summary The QuakeWorld dedicated server: the game's state qw_game*.cpp share
// ge:keywords qw_game game-state
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#pragma once

#include "shooters_edge/games/q1/net/qw_game.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/num.hpp"
#include "mod/loader.hpp"
#include "net/packet.hpp"
#include "quakec/file.hpp"
#include "server/homemap.hpp"
#include "server/overtime.hpp"
#include "server/web_files.hpp"
#include "shooter/midair.hpp"
#include "shooter/settings.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/classic/content/web_serve.hpp"
#include "shooters_edge/classic/protocol/masters.hpp"
#include "shooters_edge/classic/protocol/wire.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/lobby_room.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix_dedicated.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_cheats.hpp"
#include "shooters_edge/games/q1/net/qw_coop.hpp"
#include "shooters_edge/games/q1/net/qw_coop_game.hpp"
#include "shooters_edge/games/q1/net/qw_endpoint_cfg.hpp"
#include "shooters_edge/games/q1/net/qw_game_names.hpp"
#include "shooters_edge/games/q1/net/qw_game_tv.hpp"
#include "shooters_edge/games/q1/net/qw_login.hpp"
#include "shooters_edge/games/q1/net/qw_match_rules.hpp"
#include "shooters_edge/games/q1/net/qw_qtv.hpp"
#include "shooters_edge/games/q1/net/qw_referee.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/net/qw_sheet.hpp"
#include "shooters_edge/games/q1/net/qw_stats.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qvm_server.hpp"
#include "shooters_edge/net/live_settings.hpp"
#include "shooters_edge/net/map_repo_host.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/server_words.hpp"
#include "shooters_edge/net/tally.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/dedicated.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/lobby.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::net {
namespace detail::qw_game {
namespace gs = ge::server;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace srv = shooters_edge::server;

struct Game {
  const sv::RulesCommon* told_rules = nullptr;  // the rules whose console lines were printed
  size_t told = 0;                              // how many of them
  // The C++ mod packages named in sv_mod (docs/mods.md § On the server), open while any rules run.
  std::vector<std::unique_ptr<ge::mod::LoadedMod>> packages;
  ge::quakec::Progs progs;
  std::string progs_crc;  // the program file's CRC-16 as a decimal (`*progs`; "": the baseline)
  const ge::quakec::Progs* program = &progs;  // the one played: `progs`, or a listen's own
  std::vector<uint8_t> module;  // the mod's compiled module (a .qvm); empty: `program`
  // The mod's game library (`GameModule::library_rules`): plays in place of both on any map.
  std::string native_library;
  std::shared_ptr<cl::LoadedMap> map;  // the spec's models point into it: outlives `rules`
  sv::RulesRunner rules;               // reads `progs`
  std::unique_ptr<QwServer> qw;        // serves `rules` once the core hands it the port
  ServerConfig cfg;
  gs::ServerConfig settings;  // the settings now, a vote's with them: every map is made from it
  gs::ServerConfig typed;     // the console's as last taken (`configured`), no vote's in them
  // The game folder the maps are read from (empty: the arena only): a dedicated server's own, a
  // listen server's the window's, read in place (the whole folder's packs are not copied at
  // every map; the window's files outlive the listen, and a change of them starts it afresh).
  cl::SearchPath own_files;
  const cl::SearchPath* host_files = nullptr;
  const cl::SearchPath& files() const { return host_files != nullptr ? *host_files : own_files; }
  // Classic remix on a dedicated server (client/remix/remix_dedicated.hpp): the other game's files
  // the maps are read through while the cr_ rules turn it on, and the console's line about it.
  cl::RemixFiles remix;
  cl::RunningRemix remix_run;  // the cr_ rules as the map played took them
  std::string remix_said;
  int changes = 0;       // maps changed to
  std::string failed;    // why the last change did not happen ("": it did)
  std::string held_map;  // the next map, while the intermission keeps the scores up
  // sv_map_repo (genres/shooter/map_repo.hpp): a map the server lacks fetched before the change,
  // which waits on it; `repo_over` (below): whether that change ends the match.
  ge::shooter::MapRepoHost repo;
  ge::shooter::MapRepoIndex repo_index;  // the maps the repositories offer, for the map list
  // The lobby and the bots (sv_lobby, the server's bot seats; null: neither); without sv_lobby, one
  // long match.
  std::unique_ptr<cl::Room> room;
  std::array<const sv::RulesCommon*, gs::kLobbySeats> applied{};  // the rules a seat's team is on
  std::array<gs::Team, gs::kLobbySeats> shown{};                  // the team its user info says
  int said = 0;                                                   // the lobby's lines printed
  OvertimeRun overtime;  // a lobby's match tied at its time limit (qw_match_rules.hpp)
  gs::HomeWatch home;    // an empty server's wait before its home map (sv_homemap)
  std::array<double, gs::kLobbySeats> held_told{};  // when a held fire was last told, a seat
  // With a QuakeWorld game's packs in the folder: its item names and server words as local info
  // (profiles/items.hpp, profiles/words.hpp), set on every map before the rules start.
  std::vector<std::string> info_lines;
  // The masters it reports to (`setmaster`, `heartbeat`) and what they said for the console.
  ge::classic::protocol::Masters masters;
  std::vector<std::string> masters_said;
  std::vector<std::string> shared_masters;  // the servers folder's to tell, until `setmaster`
  // What the map repositories' fetch told the players, for the server's own console too.
  std::vector<std::string> repo_said;
  // A listen server's window (ServerConfig::host; slot 0 its local seat); null when dedicated.
  cl::ListenHost* host = nullptr;
  // A dedicated server with `sv_coop 1`: the campaign in coop in place of the match (every call
  // below hands over to it; the match's own members stay empty).
  std::unique_ptr<CoopGame> coop;
  // The players' votes on the settings for this map (engine/server/vote.hpp): a passed one is
  // written into `settings.rules`, so a restart keeps it, and put back when the map changes.
  gs::VoteBook vote;
  uint32_t sheet_watchers = 0;           // the slots that asked for the settings sheet (sheet.hpp)
  std::array<QwSheetOut, 32> sheet_out;  // each slot's sheet still going out
  // Timeouts in the match (engine/server/timeout.hpp): the rules paused while one is on, by the
  // server's clock (`now_s`, which runs on through the pause).
  gs::TimeoutBook timeout;
  bool timeout_held = false;  // the rules paused for it
  bool repo_over = true;
  QwReferee referee;  // the admin in the game (qw_referee.hpp), on a program of the server's own
  double now_s = 0;
  // The stream port for QuakeWorld relays (qw_qtv.hpp; tv_streamport 0: none).
  int qtv_port = 0;
  QtvConfig qtv_cfg;
  std::unique_ptr<QtvPort> qtv;
  // The server's own web files (sv_http_port): what a client lacks, over HTTPS.
  gs::WebFiles web;
  // The logins (sv_login, qw_login.hpp; null: none asked and no service handed in).
  std::unique_ptr<QwLogin> login;
  // The match tallied each frame; the last one's report, taken once by `match_report`.
  MatchTally tally{&qw_stats_game()};
  CheatWatch cheats;     // the speed check's cuts scored (qw_cheats.hpp), into the report
  StatsEyes stats_eyes;  // the weapon stats' last frame (qw_stats.hpp)
  ge::net::MatchReport report;
  bool report_ready = false;
  ge::net::MatchReport last_stats;  // the last match's, for `laststats` (none: no players)
  // The match as the core records it (qw_game_tv.hpp): a stream of the server's own.
  std::unique_ptr<QwTv> tv = std::make_unique<QwTv>();
  ~Game() {
    if (qtv && qw) qtv_close(*qtv, *qw);
    if (qw) qw_tv_stop(*tv, *qw);
    qtv.reset();
    coop.reset();
    qw.reset();
    rules = {};  // its views into the map go before the map does
    map.reset();
  }
};

void host_bind(Game& g);
// A line printed to a listen server's local seat: its own player's (slot 0) goes to the window.

void host_print(void* ctx, int slot, int level, const std::string& text);
void host_voice(void* ctx, int slot, const SvcMsg& v);
void host_tap(void* ctx, const sv::RulesCommon& game);
const std::vector<gs::GameRule>& all_rules();
bool rule_fits(const std::string& rule, const std::string& value, std::string& error);
bool ask_load(const Game& g, const sv::RulesRunner& rules, std::string& error);
bool open_map(const Game& g, const std::string& name, std::shared_ptr<cl::LoadedMap>& map,
              sv::RulesRunner& rules, std::string& error,
              std::shared_ptr<cl::LoadedMap> supplied = nullptr,
              const sv::RulesRunner* carry_from = nullptr);
void hold_limits(const sv::RulesRunner& rules);
bool open_room(Game& g, std::string& error, bool asked = false);
void* create(const gs::ServerConfig& c, std::string& error);
bool act_vote_check(const Game& g, std::string_view name, std::string_view value,
                    gs::VoteCheck& out);
bool vote_check(void* ctx, std::string_view name, std::string_view value, gs::VoteCheck& out);
void sheet_rows(const Game& g, gs::SettingsSheet& out);
void sheet_resend(Game& g);
void vote_turn(Game& g);
void vote_sync(Game& g);
void timeout_turn(Game& g);
bool timeout_words(Game& g, int slot, const std::string& line);
bool move_to(Game& g, const std::string& name, bool match_over, std::string& error,
             std::shared_ptr<cl::LoadedMap> supplied = nullptr);
double rule_number(const Game& g, const char* name);
void tally(Game& g);
void overtime_turn(Game& g);
void home_turn(Game& g);
void change_if_asked(Game& g);
void sync_host(Game& g);
void sync_seats(Game& g);
void lobby_turn(Game& g);
void lobby_words(Game& g);
QwRefereeGame referee_game(Game& g);
bool room_words(void* ctx, int slot, const std::string& line);
void frame(void* g);
gs::LobbyPhase phase(const void* g);
bool match_report(void* g, ge::net::MatchReport& out);
int seated(const void* g);
std::string status(const void* g);
Game& of(void* g);
bool configured(void* g, const gs::ServerConfig& c, std::string& error);
gs::ServerGame make();

}  // namespace detail::qw_game

}  // namespace shooters_edge::net
