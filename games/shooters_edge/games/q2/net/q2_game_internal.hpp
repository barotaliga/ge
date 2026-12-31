// Quake II's dedicated server game, the parts its files share: the game's state and the
// calls one file makes into another. Not part of the public API (q2_game.hpp).
//
// ge:summary Quake II's dedicated server game: the state and cross-file calls of q2_game*.cpp
// ge:keywords q2-dedicated-server q2_game game-state
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#pragma once

#include "shooters_edge/games/q2/net/q2_game.hpp"

#include "shooters_edge/classic/match_log.hpp"
#include "shooters_edge/classic/protocol/masters.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "core/num.hpp"
#include "net/tcp_socket.hpp"
#include "server/admission.hpp"
#include "server/idle.hpp"
#include "server/limit.hpp"
#include "server/lrcon.hpp"
#include "server/names.hpp"
#include "server/rate.hpp"
#include "server/skew.hpp"
#include "server/status.hpp"
#include "server/web_files.hpp"
#include "shooters_edge/bots/bot_guest.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/classic/content/web_serve.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/hot_append.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix_dedicated.hpp"
#include "shooters_edge/games/q2/net/q2_admin.hpp"
#include "shooters_edge/games/q2/net/q2_game_tv.hpp"
#include "shooters_edge/games/q2/net/q2_login.hpp"
#include "shooters_edge/games/q2/net/q2_match.hpp"
#include "shooters_edge/games/q2/net/q2_mvd_relay.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_net_download.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_pov_record.hpp"
#include "shooters_edge/games/q2/net/q2_votes.hpp"
#include "shooters_edge/games/q2/server/q2_mapfix.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_save.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"
#include "shooters_edge/net/map_repo_host.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/rules_settings.hpp"
#include "shooters_edge/net/server_words.hpp"
#include "shooters_edge/net/tally.hpp"
#include "shooters_edge/server/commands_ran.hpp"

namespace shooters_edge::net {
namespace gc = ge::classic;

namespace detail::q2_game {
namespace cl = shooters_edge::client;
namespace gs = ge::server;

namespace cp = ge::classic::protocol;

struct Game {
  // The install's root and the game folder the files were opened from (`fs_restart` opens them
  // again).
  std::string root, folder;
  // The masters it reports to (`setmaster`, `heartbeat`;
  // shooters_edge/classic/protocol/masters.hpp).
  ge::classic::protocol::Masters masters;
  std::vector<std::string> shared_masters;  // the servers folder's to tell, until `setmaster`
  cl::SearchPath files;
  // Classic remix on a dedicated server (client/remix/remix_dedicated.hpp): the other game's files
  // the maps are read through while the cr_ rules turn it on.
  cl::RemixFiles remix;
  cl::RunningRemix remix_run;  // the cr_ rules as the map played took them
  std::shared_ptr<cl::LoadedMap> map;
  sv::RulesRunner rules;
  Q2NetConfig cfg;
  gs::WebFiles web;                  // the server's own web files (sv_http_port)
  std::unique_ptr<Q2NetServer> net;  // on the network only
  // The logins (q2_login.hpp), when sv_login asks for them or the server has accounts.
  gs::LoginSettings login_set;
  ge::account::Service* accounts = nullptr;
  ge::net::Transport* account_link = nullptr;
  int64_t (*unix_us)() = nullptr;
  const ge::net::SignKeys* signer = nullptr;  // signs the seats `sv_ranked` offers a master
  std::string base;                           // the ladder's game: Quake II's folder
  bool logins_wanted = false;
  std::unique_ptr<Q2Login> login;
  // The relay (q2_mvd_relay.hpp): once relay mode starts it takes the port from the game.
  Q2Relay relay;
  ge::net::Transport* port = nullptr;
  bool relayed = false;  // the game's clients were sent away to the relay
  double now_s = 0;
  // The maps mended as they load (games/q2/server/q2_mapfix.hpp): sv_vispatch, sv_entpath; what
  // that said, for the log once the network is up.
  bool vis_patch = true;
  std::string ent_path;
  std::vector<std::string> said;
  std::string mode;  // `gamemode`'s choice for the next map ("": as it is)
  // CINEMATIC AND PICTURE LEVELS (show_level): the files still to show after the one on now, the
  // map that follows them ("" none), the `nextserver` text we set (run as ours when unchanged),
  // whether this show's `nextserver` was taken; `sv_cinematics` (0: a movie with something after it
  // is skipped).
  std::vector<std::string> shows;
  std::string show_map, show_next;
  // The map a new game starts on: the game folder's default.cfg's `newgame` (a mission pack's own
  // first map), else base1.
  std::string first_map = "base1";
  bool show_taken = false, show_new_game = false, cinematics = true;
  bool drop_told = false;    // the stopped map's error handed to the core (drop_error)
  bool host_seated = false;  // the window's player (slot 0) on the rules now playing
  // What the console printed and was handed on (console_lines): the rules' lines told so far.
  const sv::RulesCommon* told_rules = nullptr;
  size_t told = 0;
  ge::gen3::MatchLog match_log;  // sv_matchlog: the file each match is told in (match_log_frame)
  // Each slot's shots told to the recording's commands track so far (tv_commands).
  mutable uint32_t shots_told[sh::kMaxClients] = {};
  mutable Q2Tv tv;  // the broadcast's stream of the match (q2_game_tv.hpp)
  int changes = 0;  // maps moved to (the window's own server: its view follows them)
  Q2Votes votes;    // the players' votes and the settings sheet (q2_votes.hpp)
  // The match: the lobby, timeouts, overtime (q2_match.hpp), opened with the network from the
  // settings the server started with.
  Q2Match match;
  gs::ServerConfig match_cfg;
  // The server's bot seats (bots/bot_seats.hpp): players with no connection, their moves run
  // each frame after the clients'.
  bots::BotSeats bots;
  // THE WINDOW'S OWN SERVER (client/listen/listen.hpp's ListenHost; null on a dedicated one): its
  // player is slot 0, a seat with no connection the window moves; a map the rules ask for is read
  // by the window (`host->asked`) and handed back (`host_change`).
  cl::ListenHost* host = nullptr;
  std::vector<sh::Packet> host_moves;  // the window's player's moves for the next frame
  std::string host_asked;              // the map last asked of the window, until it comes
  std::string typed_map;  // the map a console's line asked for (`map`, `gamemap`), until it starts
  std::shared_ptr<cl::LoadedMap> supplied;  // the map the window read for the change under way
  // sv_map_repo (net/map_repo_host.hpp): a map the server lacks fetched before the change, which
  // waits on it; `repo_failed` says why the last one did not come.
  ge::shooter::MapRepoHost repo;
  std::string repo_failed;
  ge::shooter::MapRepoIndex repo_index;  // the maps the repositories offer, for the map list
};

// The bots' moves for the next frame, one rules step long.

std::span<const gs::GameRule> all_rules();
bool endpoint_number(const gs::ServerConfig& c, const char* name, int most, int& out,
                     std::string& error);
bool net_settings(const gs::ServerConfig& c, const std::string& base, Q2NetConfig& cfg,
                  Q2RelayConfig& rc, std::string& error);
bool configured(void* g, const gs::ServerConfig& c, std::string& error);
bool match_log_take(Game& g, const gs::ServerConfig& c, std::string& error);
void match_log_frame(Game& g);
void mvd_limits(const Q2NetConfig& cfg, Q2MvdConfig& mvd);
bool switch_on(const gs::ServerConfig& c, const char* name);
std::string first_mod(const std::string& mods);
int players(const gs::ServerConfig& c);
int slots(const gs::ServerConfig& c);
const gs::ServerGame& make();
void bot_moves(Game& g, std::vector<sh::Packet>& out);
bool seat_bots(Game& g, int count, std::string& error);
void bots_enter(Game& g);
void mend(Game& g, cl::LoadedMap& m);
void* create(const gs::ServerConfig& c, std::string& error);
bool is_movie(const std::string& f);
bool coop_on(const Game& g);
void start_show(Game& g);
bool take_shows(Game& g);
void next_server(Game& g, int32_t count);
void keep_autosave(Game& g);
bool save_words(Game& g, const std::vector<std::string>& w, std::string& out);
void change_level(Game& g);
void masters_send(Game& game, const std::vector<cp::MasterSend>& out);
void destroy(void* g);
void quit(void* g, const std::string& reason, bool restart);
void maps(const void* g, std::vector<std::string>& out);
void sockets(const void* g, std::vector<std::pair<std::string, ge::net::Address>>& out);
void reopened(void* g, ge::net::Transport& port);
double frame_seconds(const void* g);
std::string drop_error(void* g);
void crash(void* g, const std::string& text);
void frame(void* g);
int seated(const void* g);
int people(const void* g);
void rest(void* g, bool resting);
uint64_t hash(const void* g);
std::string variant(const void*);
void fill_status(const void* g, ge::net::Status& st);
std::string rule_now(const void* g, const char* name);
bool serve(void* g, ge::net::Transport& port, std::string& error);
void net_frame(void* g, int64_t now_us);
void tv_frame(const void* g, std::vector<uint8_t>& out);
void tv_keyframe(const void* g, std::vector<uint8_t>& out);
std::string dump_name(const std::string& typed);
bool iequal_tail(const std::string& s, const char* tail);
void print_lines(Game& game, const std::string& text);
bool console_line(void* g, const std::string& line);
void console_lines(void* g, std::vector<std::string>& out);
void player_view(const void* g, int player, std::vector<uint8_t>& out);
void tv_commands(const void* g, std::vector<ge::replay::PlayerCommand>& out);
gs::LobbyPhase phase(const void* g);
// The window's own server (q2_game_host.cpp).
void host_bind(Game& g);
void sync_host(Game& g);
void host_tap(void* ctx, const sv::RulesCommon& rules);
void host_print(void* ctx, int level, const std::string& text);
void take_host_moves(Game& g, std::vector<sh::Packet>& out);

}  // namespace detail::q2_game

}  // namespace shooters_edge::net
