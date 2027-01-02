// The QuakeWorld dedicated server: the mod's server, its map, the endpoint on the core's port:
// the frames, the masters, serving, the console, the status and the listen seat's calls.
//
// ge:summary Shooter's Edge's playable dedicated server's definitions: create, serve, the frames
// ge:keywords qw_game serve net_frame create status masters host-calls
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#include "shooters_edge/games/q1/net/qw_game.hpp"

#include "replay/metadata.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/games/q1/client/q1_metadata.hpp"
#include "shooters_edge/games/q1/net/qw_game_internal.hpp"
#include "shooters_edge/games/q1/net/qw_stats.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/server/report_metadata.hpp"

#include <utility>

namespace shooters_edge::net {

using namespace detail::qw_game;

namespace detail::qw_game {

namespace cp = ge::classic::protocol;

void masters_send(Game& game, const std::vector<cp::MasterSend>& out) {
  if (!game.qw || game.qw->transport == nullptr) return;
  for (const cp::MasterSend& m : out)
    ge::net::transport_send(*game.qw->transport, m.to, m.bytes.data(), m.bytes.size(),
                            static_cast<int64_t>(game.qw->now * 1e6));
}

// The masters told the server is going (Quake's `C`), then the game freed.
void destroy(void* g) {
  Game* game = static_cast<Game*>(g);
  if (game->qw) qw_shutdown(*game->qw, "server shutdown\n");
  std::vector<cp::MasterSend> out;
  std::vector<std::string> said;
  cp::masters_shutdown(game->masters, out, said);
  masters_send(*game, out);
  delete game;
}

double frame_seconds(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  return game.coop ? sv::kCampaignStep : game.rules->sv.set.mintic;
}

// A bot's move length: the server's frame, ms.
int frame_msec(const Game& g) {
  return static_cast<int>(ge::core::num::round(g.rules->sv.set.mintic * 1000));
}

// Offline: the mod's frame with nobody's moves, its streams emptied as the endpoint would.
void frame(void* g) {
  Game& game = *static_cast<Game*>(g);
  if (game.coop) return coop_frame(*game.coop);
  std::vector<sh::Packet> moves;
  if (game.room) cl::room_packets(*game.room, game.rules, frame_msec(game), moves);
  game.rules.frame(moves.data(), static_cast<int>(moves.size()));
  tally(game);
  overtime_turn(game);
  sv::RulesCommon& now = *game.rules;
  now.out.all.clear();
  for (auto& one : now.out.one) one.clear();
  sv::clear_frame(now.out);
  lobby_turn(game);
  change_if_asked(game);
  lobby_words(game);
}

// The ban and VIP lists `writeip` and `vip_writeip` saved, read back at start (a line they do not
// take is left out).
void load_bans(QwServer& s) {
  gs::ban_file_read(s.bans, s.cfg.ban_file, qw_unix_time(s));
  std::string line, out;
  if (!s.cfg.vip_file.empty()) {
    std::ifstream f(s.cfg.vip_file);
    while (std::getline(f, line))
      if (line.rfind("vip_addip ", 0) == 0) gs::vip_command(s.vips, line, qw_unix_time(s), out);
  }
}

// The lobby's lock and prewar on a client (qw_match_rules.hpp); the referee's lock and picking.
bool may_play(void* ctx, const std::string& name, std::string& why) {
  const Game& g = *static_cast<const Game*>(ctx);
  why = qw_referee_lock(g.referee, g.now_s);
  if (why.empty() && g.room && g.settings.lobby != 0) why = lock_refusal(g.room->lobby, name);
  return why.empty();
}
uint8_t move_buttons(void* ctx, int slot, uint8_t buttons) {
  Game& g = *static_cast<Game*>(ctx);
  buttons = qw_referee_buttons(g.referee, referee_game(g), slot, buttons);
  if (!g.room || g.settings.lobby == 0 || slot < 0 || slot >= gs::kLobbySeats) return buttons;
  std::string tell;
  buttons = prewar_buttons(g.room->lobby, slot, buttons, g.rules->sv.time,
                           g.held_told[static_cast<size_t>(slot)], tell);
  if (!tell.empty() && g.qw) client_print(*g.qw, slot, 2, tell);
  return buttons;
}
// The stats words the mod left (net/tally.hpp `tally_stats_words`).
bool stats_after(void* ctx, int slot, const std::string& line) {
  Game& g = *static_cast<Game*>(ctx);
  if (!g.qw || sv::qc_of(g.rules) == nullptr) return false;
  std::string out;
  if (!tally_stats_words(g.tally, g.last_stats, g.rules->world, slot,
                         rule_number(g, "teamplay") != 0, line, out))
    return false;
  client_print(*g.qw, slot, 2, out + "\n");
  return true;
}

// A client's words: a login's first (qw_login.hpp), then the lobby's and the votes'.
bool game_words(void* ctx, int slot, const std::string& line) {
  Game& game = *static_cast<Game*>(ctx);
  if (game.login && qw_login_line(*game.login, slot, line)) return true;
  return room_words(ctx, slot, line);
}

// The masters' heartbeat at the frame (the first frame starts the list).
void masters_turn(Game& game, int64_t now_us) {
  const double now_s = static_cast<double>(now_us) / 1e6;
  if (!cp::masters_started(game.masters)) {
    cp::masters_start(game.masters, cp::MasterFamily::qw, now_s);
  }
  std::vector<cp::MasterSend> out;
  if (!game.shared_masters.empty())
    cp::set_masters(game.masters, std::exchange(game.shared_masters, {}), cp::resolve_master,
                    game.masters_said, out);
  cp::masters_frame(game.masters, now_s, qw_count(*game.qw, ConnState::connected), {}, true, out,
                    game.masters_said);
  masters_send(game, out);
}

// `setmaster` and `heartbeat` on the server's console; false for any other line.
bool masters_line(Game& game, const std::string& line) {
  std::vector<std::string> w;
  for (size_t at = 0; at < line.size();) {
    const size_t start = line.find_first_not_of(" \t", at);
    if (start == std::string::npos) break;
    const size_t end = std::min(line.find_first_of(" \t", start), line.size());
    w.push_back(line.substr(start, end - start));
    at = end;
  }
  if (w.empty() || (w[0] != "setmaster" && w[0] != "heartbeat")) return false;
  if (w[0] == "heartbeat") {
    cp::force_heartbeat(game.masters);
    return true;
  }
  game.shared_masters.clear();
  std::vector<cp::MasterSend> out;
  cp::set_masters(game.masters, {w.begin() + 1, w.end()}, cp::resolve_master, game.masters_said,
                  out);
  masters_send(game, out);
  return true;
}

bool serve(void* g, ge::net::Transport& port, std::string& error) {
  Game& game = *static_cast<Game*>(g);
  if (game.coop) return coop_serve(*game.coop, port, error);
  game.qw = std::make_unique<QwServer>();
  // Game files offered to a client lacking one (a skin, a figure), listed for `listskins`.
  game.cfg.read_file = [&game](const std::string& path, std::vector<uint8_t>* out) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> got =
        ge::classic::content::served_file(game.files(), path, store);
    out->assign(got.begin(), got.end());
    return !out->empty();
  };
  // The archive a file served comes out of, so a client keeps it there (engine/vfs/partial.hpp).
  game.cfg.file_origin = [&game](const std::string& path, ge::vfs::ArchiveOrigin* out) {
    return ge::classic::content::served_origin(game.files(), path, out);
  };
  game.cfg.map_pack =  // `*mappack`, for our own clients
      std::bind_front(ge::classic::content::served_map_pack, std::cref(game.files()));
  game.cfg.list_files = [&game] {
    std::vector<std::string> names;
    for (const ge::vfs::Listed& l : ge::vfs::list(game.files().vfs)) names.emplace_back(l.name);
    return names;
  };
  // The web files opened first, so the server info names their address.
  if (game.host == nullptr && game.cfg.web.port > 0) {
    QwServer* qw = game.qw.get();
    ge::classic::content::WebServe ws;
    ws.game_folder = game.cfg.gamedir;
    ws.base_folder = "qw";
    ws.kinds = ge::classic::content::quake_web_kinds();
    ws.allowed = [qw](const std::string& path) {
      std::string why;
      return qw_download_allowed(*qw, path, why);
    };
    if (!gs::web_files_open(game.web, game.cfg.web, ge::net::ipv4(0, 0, 0, 0, 0),
                            ge::classic::content::web_serve_lookup(game.files(), std::move(ws)),
                            error))
      return false;
    game.cfg.web_url = game.web.url;
    game.cfg.web_pin = game.web.pin;
    std::printf("web files: %s (%s kB/s each player, %s kB/s in all)\n", game.web.url.c_str(),
                game.cfg.web.rate_player_kb > 0
                    ? std::to_string(game.cfg.web.rate_player_kb).c_str()
                    : "no cap",
                game.cfg.web.rate_kb > 0 ? std::to_string(game.cfg.web.rate_kb).c_str() : "no cap");
  }
  if (!qw_start(*game.qw, game.rules, port, game.cfg, error)) return false;
  load_bans(*game.qw);
  game.qw->game_command = game_words;
  game.qw->game_command_after = stats_after;
  game.qw->game_ctx = &game;
  game.rules->word_left = stats_after;  // the first map's (bind_map sets each next one's)
  game.rules->word_left_ctx = &game;
  game.qw->may_play = may_play;
  game.qw->buttons = move_buttons;
  qw_referee_hooks(*game.qw, game.referee);
  // Logins, on a dedicated server and on the window's own match (its local seat never asked).
  if (qw_login_wanted(game.settings)) {
    game.login = std::make_unique<QwLogin>();
    if (!qw_login_open(*game.login, *game.qw, game.settings, error)) return false;
  }
  if (game.host != nullptr) {  // the window's player: slot 0, a local seat the window moves
    if (!qw_add_local(*game.qw, 0, game.host->player, error, false)) return false;
    game.qw->clients[0].rules_active = false;  // sync_host puts it on the map
    game.qw->local_tap = host_tap;
    game.qw->local_print = host_print;
    game.qw->local_voice = host_voice;
    game.qw->local_ctx = game.host;
  }
  if (game.qtv_port > 0) {
    game.qtv = std::make_unique<QtvPort>();
    if (!qtv_open(*game.qtv, ge::net::ipv4(0, 0, 0, 0, static_cast<uint16_t>(game.qtv_port)),
                  game.qtv_cfg, error))
      return false;
  }
  sync_host(game);
  sync_seats(game);
  return true;
}

void net_frame(void* g, int64_t now_us) {
  Game& game = *static_cast<Game*>(g);
  if (game.coop) return coop_net_frame(*game.coop, now_us);
  if (!game.qw->resting) {  // resting, the bots think nothing either
    if (game.room) cl::room_packets(*game.room, game.rules, frame_msec(game), game.qw->local_moves);
  }
  const gs::LobbyPhase phase = game.room ? game.room->lobby.phase : gs::LobbyPhase::warmup;
  game.qw->match_on = game.settings.lobby != 0 &&
                      (phase == gs::LobbyPhase::countdown || phase == gs::LobbyPhase::match);
  qw_frame(*game.qw, now_us);
  gs::web_files_frame(game.web, static_cast<double>(now_us) / 1e6);
  masters_turn(game, now_us);
  if (game.login) qw_login_frame(*game.login);
  tally(game);
  overtime_turn(game);
  if (game.qtv) qtv_update(*game.qtv, *game.qw);
  sync_host(game);
  sync_seats(game);
  vote_sync(game);
  game.now_s = static_cast<double>(now_us) / 1e6;
  gs::timeout_tick(game.timeout, game.now_s);
  home_turn(game);
  timeout_turn(game);
  qw_referee_frame(game.referee, referee_game(game));
  lobby_turn(game);
  step_map_repo_index(game.repo_index, game.repo, game.now_s);
  change_if_asked(game);
  lobby_words(game);
  sync_host(game);
  sync_seats(game);  // a new map's seats
}

// The rules' console lines since the last call (a new map's from its first).
void console_lines(void* g, std::vector<std::string>& out) {
  Game& game = *static_cast<Game*>(g);
  for (std::string& line : game.repo_said) out.push_back(std::move(line));
  game.repo_said.clear();
  if (game.coop) return coop_console_lines(*game.coop, out);
  if (!game.rules) return;
  const sv::RulesCommon& now = *game.rules;
  if (&now != game.told_rules || game.told > now.console.size()) {
    game.told_rules = &now;
    game.told = 0;
  }
  for (; game.told < now.console.size(); game.told++)
    out.push_back(ge::classic::plain_log(now.console[game.told]));
  for (std::string& line : game.masters_said) out.push_back(std::move(line));
  game.masters_said.clear();
  if (game.qw) qw_pov_lines(*game.qw, out);
}

// Whether `line` sets one of the server's settings the running rules have no word for: the
// endpoint's own (`sv_maxrate`), which `configured` takes, so the rules are not asked about it.
bool endpoint_setting(const Game& g, const std::string& line) {
  const std::string name = line.substr(0, line.find(' '));
  if (name.size() == line.size() || (g.rules && g.rules->cvars.find(name) != nullptr)) return false;
  const gs::ServerGame& served = shooters_edge::net::qw_game();
  for (int i = 0; i < served.rule_count; i++)
    if (name == served.rules[i].name) return true;
  return false;
}

// A server console line the core does not know: the endpoint's admin words (users, status, kick,
// the aids; qw_admin.hpp), then the rules' own (`map`, a mod's words).
bool console_line(void* g, const std::string& line) {
  Game& game = *static_cast<Game*>(g);
  if (game.coop) return coop_console(*game.coop, line) || endpoint_setting(game, line);
  if (masters_line(game, line)) return true;
  std::string answer;
  if (game.qw && qw_admin(*game.qw, line, answer)) {
    size_t at = 0;
    while (at < answer.size()) {
      const size_t end = answer.find('\n', at);
      game.repo_said.push_back(answer.substr(at, end == std::string::npos ? end : end - at));
      if (end == std::string::npos) break;
      at = end + 1;
    }
    return true;
  }
  if (!game.rules) return false;
  if (endpoint_setting(game, line)) return true;
  const size_t before = game.rules->console.size();
  if (game.rules.console(line)) return true;
  game.rules->console.resize(before);  // its own "Unknown command": the server's console says so
  return false;
}

// The settings moved while the server runs: the endpoint's in force at once, the rules' for every
// map from the next on (the running one has them line by line), a vote's kept. What only the start
// can take (how it listens, its web port, its map repositories) stays, and a changed one is said.
bool configured(void* g, const gs::ServerConfig& c, std::string& error) {
  Game& game = *static_cast<Game*>(g);
  if (game.coop) return coop_configured(*game.coop, c, error);
  for (const auto& [rule, value] : c.rules) {  // one the next map's rules would refuse
    const auto was = game.typed.rules.find(rule);
    if (value.empty() || (was != game.typed.rules.end() && was->second == value)) continue;
    if (rule == "dmflags" || is_endpoint_rule(rule) || cl::is_remix_rule(rule)) continue;
    if (rule_fits(rule, value, error)) continue;
    // The running rules had the line as it was typed: back to what they played with.
    if (const ge::console::Cvar* v = game.rules ? game.rules->cvars.find(rule) : nullptr)
      game.rules.console(
          "set " + rule + " \"" +
          (was != game.typed.rules.end() && !was->second.empty() ? was->second : v->fallback) +
          "\"");
    return false;
  }
  const ServerConfig& now = game.qw ? game.qw->cfg : game.cfg;
  ServerConfig next = now;
  if (!server_settings(c, next, error)) return false;
  next.native = now.native;
  next.native_only = now.native_only;
  next.web = now.web;
  next.map_repo = now.map_repo;
  next.map_repo_folder = now.map_repo_folder;
  next.map_repo_keep = now.map_repo_keep;
  int stream_port = game.qtv_port;  // stays; what the port asks of a relay does not
  QtvConfig stream = game.qtv ? game.qtv->cfg : game.qtv_cfg;
  if (!qtv_settings(c, stream_port, stream, error)) return false;
  (game.qtv ? game.qtv->cfg : game.qtv_cfg) = std::move(stream);
  for (std::string& line : settings_for_the_next_start(game.typed, c))
    game.repo_said.push_back(std::move(line));
  auto rules = rules_with_votes(game.settings.rules, game.typed.rules, c.rules);
  game.settings = c;
  game.settings.rules = std::move(rules);
  game.typed = c;
  game.vote.settings = gs::vote_settings(c);
  game.timeout.settings = gs::timeout_settings(c);
  if (game.host == nullptr && game.rules)
    for (const std::string& line : cl::remix_rules_moved(
             game.remix, game.remix_run, game.settings.rules, game.rules->cvars, game.repo_said))
      game.rules.console(line);
  if (game.qw)
    qw_take_settings(*game.qw, next);
  else
    game.cfg = std::move(next);
  return true;
}

// The match that just ended, once (tally.hpp).
// The lobby's phase (sv_lobby), else the match: what the core's features act on (sv_autorecord).
gs::LobbyPhase phase(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  return game.room && game.settings.lobby != 0 ? game.room->lobby.phase : gs::LobbyPhase::match;
}

bool match_report(void* g, ge::net::MatchReport& out) {
  Game& game = *static_cast<Game*>(g);
  if (!game.report_ready) return false;
  out = std::move(game.report);
  game.report_ready = false;
  return true;
}

// That match in the standard's words (docs/demo-metadata).
void demo_game(const void* g, ge::replay::metadata::Demo& demo) {
  const std::string& folder = static_cast<const Game*>(g)->cfg.gamedir;
  demo.game = client::kQwRecordedGame;
  if (!folder.empty() && folder != "id1" && folder != "qw") demo.mod.emplace().id = folder;
}

void demo_match(const void* g, const ge::net::MatchReport& r, ge::replay::metadata::Demo& demo,
                ge::replay::metadata::Match& match) {
  demo_game(g, demo);
  sv::ReportNames names;
  names.weapons = {"axe", "sg", "ssg", "ng", "sng", "gl", "rl", "lg"};
  names.items = {"armor_green", "armor_yellow", "armor_red", "health_100", "quad", "pent", "ring"};
  names.armed = true;
  sv::add_report_stats(qw_stats_game(), names, r, match);
}

int seated(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.coop) return coop_seated(*game.coop);
  return game.qw ? qw_count(*game.qw, ConnState::spawned) : 0;
}

// The people on the server: players, spectators and anyone connecting, and the window's own
// player on a match it hosts (slot 0, a local seat); every other local seat is a bot. A co-op
// game cannot tell its seats apart here: each counts, so it never rests.
int people(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.coop) return coop_seated(*game.coop);
  int n = game.host != nullptr ? 1 : 0;
  if (game.qw)
    for (const QwClient& c : game.qw->clients) n += c.state != ConnState::free && !c.local ? 1 : 0;
  return n;
}

// Those of them that are bots come over the network as a person does, and say so (`*bot`).
int joined_bots(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.coop || !game.qw) return 0;
  return static_cast<int>(std::count_if(std::begin(game.qw->clients), std::end(game.qw->clients),
                                        [](const QwClient& c) {
                                          return c.state != ConnState::free && !c.local &&
                                                 !info_get(c.userinfo, sp::kInfoBotKey).empty();
                                        }));
}

// ONLY BOTS LEFT (the core's `sv_bots_rest`): the match stands until a person connects.
void rest(void* g, bool resting) {
  Game& game = *static_cast<Game*>(g);
  if (game.qw) game.qw->resting = resting;
}

uint64_t hash(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  return game.coop ? coop_hash(*game.coop) : sv::rules_hash(*game.rules);
}

// The classic game the match is of (its content id): the hub's cards.
std::string content_id(const void* g) {
  const sv::GameModule* gm = sv::rules_module(static_cast<const Game*>(g)->rules);
  return gm != nullptr ? gm->id : "q1";
}
// The hub's record (docs/hub.md): the map, the mode the rules make, the phase, every client.
void fill_status(const void* g, ge::net::Status& st) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.map) st.map = game.map->name;
  auto number = [&](const char* name) {
    const ge::console::Cvar* v = game.rules ? game.rules->cvars.find(name) : nullptr;
    return v ? std::atoi(v->value.c_str()) : 0;
  };
  st.mode = match_mode(number("teamplay") != 0, game.coop || number("coop") != 0,
                       game.settings.maxclients);
  if (!game.held_map.empty()) st.phase = ge::net::StatusPhase::intermission;
  for (const char* name : {"fraglimit", "timelimit"}) {
    st.keys.emplace_back(name, std::to_string(number(name)));
  }
  if (const std::string mods = qw_mods_info(game.packages); !mods.empty())
    st.keys.emplace_back("*mods", mods);
  st.keys.emplace_back("*game", content_id(g));
  if (!game.qw) return;
  status_players(*game.qw, st.players);
  if (number("teamplay") == 0) return;
  status_teams(st);
}

// What the rules play by for the setting `name`: their own cvar's value, "" when they have none.
std::string rule_now(const void* g, const char* name) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.coop || !game.rules) return {};
  const ge::console::Cvar* v = game.rules->cvars.find(name);
  return v != nullptr ? v->value : std::string();
}

// The rules the mod is playing by, then the endpoint's counts.
std::string status(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.coop) return coop_status(*game.coop);
  std::string out = "map=" + game.map->name;
  if (!game.failed.empty()) out += " (no change: " + game.failed + ")";
  for (const char* name : {"deathmatch", "fraglimit", "timelimit"}) {
    const ge::console::Cvar* v = game.rules->cvars.find(name);
    out.append(" ").append(name).append("=").append(v ? v->value : "?");
  }
  if (game.room) {
    const gs::Lobby& l = game.room->lobby;
    int bots = 0;
    for (const auto& b : game.room->seats.bots) bots += b ? 1 : 0;
    out.append(" bots=").append(std::to_string(bots));
    if (game.settings.lobby != 0)
      out.append(" lobby=")
          .append(gs::phase_name(l.phase))
          .append(" ready=")
          .append(std::to_string(gs::lobby_ready_count(l)))
          .append("/")
          .append(std::to_string(gs::lobby_seated(l)))
          .append(" matches=")
          .append(std::to_string(l.matches));
  }
  if (gs::timeout_paused(game.timeout))
    out += game.timeout.phase == gs::TimeoutPhase::out ? " timeout=out" : " timeout=resuming";
  if (!game.qw) return out + " offline";
  const ServerCounts& n = game.qw->counts;
  char counts[128];
  std::snprintf(counts, sizeof counts, " connected=%d connects=%lld drops=%lld out=%lld B",
                qw_count(*game.qw, ConnState::connected), static_cast<long long>(n.connects),
                static_cast<long long>(n.drops), static_cast<long long>(n.bytes_out));
  return out + counts;
}

// ---- A listen server's calls (cl::ListenHost) ----

Game& of(void* g) { return *static_cast<Game*>(g); }

bool host_words(void* g, const std::string& line) {
  Game& game = *static_cast<Game*>(g);
  const bool taken = room_words(&game, 0, line);
  sync_host(game);
  sync_seats(game);
  lobby_turn(game);  // the answer goes out with the next frame
  lobby_words(game);
  return taken;
}

bool host_admin(void* g, const std::string& line, std::string& out) {
  return of(g).qw && qw_admin(*of(g).qw, line, out);
}

void host_move(void* g, const sh::Packet& p) {
  if (of(g).qw) of(g).qw->local_moves.push_back(p);
}

bool host_change(void* g, std::shared_ptr<cl::LoadedMap> map, std::string& error) {
  Game& game = *static_cast<Game*>(g);
  const std::string name = map->name;
  if (!move_to(game, name, true, error, std::move(map))) return false;
  sync_host(game);
  sync_seats(game);
  return true;
}

void host_info(void* g, const std::string& key, const std::string& value) {
  if (of(g).qw) qw_set_info(*of(g).qw, 0, key, value);
}

// The window's player talking: his voice message relayed by the endpoint as a client's.
void host_speak(void* g, int gen, int seq, const std::vector<uint8_t>& data) {
  Game& game = *static_cast<Game*>(g);
  if (!game.qw) return;
  ClcMsg m;
  m.id = clc::voice;
  m.gen = gen;
  m.seq = seq;
  m.data = data;
  qw_local_voice(*game.qw, 0, m);
}

// The window's player's string command (a chat line, his voice's target), as a client's.
void host_command(void* g, const std::string& line) {
  if (of(g).qw) string_command(*of(g).qw, 0, line);
}

void host_bind(Game& g) {
  if (g.host == nullptr) return;
  cl::ListenHost& h = *g.host;
  h.game = &g;
  h.rules = &g.rules;
  h.room = g.room.get();
  h.map = g.map;
  h.changes = g.changes;
  h.words = host_words;
  h.move = host_move;
  h.change = host_change;
  h.set_info = host_info;
  h.speak = host_speak;
  h.admin = host_admin;
  h.command = host_command;
}

// The broadcast and a player's view (qw_game_tv.hpp): the QuakeWorld endpoint's own stream; a
// campaign in coop is not recorded.
void tv_frame(const void* g, std::vector<uint8_t>& out) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.qw && !game.coop) qw_tv_frame(*game.tv, *game.qw, out);
}

void tv_keyframe(const void* g, std::vector<uint8_t>& out) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.qw && !game.coop) qw_tv_keyframe(*game.tv, *game.qw, out);
}

void player_view(const void* g, int player, std::vector<uint8_t>& out) {
  const Game& game = *static_cast<const Game*>(g);
  if (game.qw && !game.coop) return mvd_player_view(*game.qw, player, out);
  out.assign(1, 0);
}

gs::ServerGame make() {
  gs::ServerGame g;
  g.binary = "sesv";
  g.title = "Shooter's Edge";
  g.version_text = kProgramVersion;
  g.protocol = ge::net::protocol_id("shooters_edge", 1);
  g.default_port = server::kServerPort;
  g.discovery_port = 0;  // QuakeWorld browsers ask the port itself (status, ping)
  g.max_clients = 32;
  g.default_map = "arena";
  g.base_dir = kGameFolder;
  g.scope_names = "qw q1";
  g.data_folder = shared_data;
  g.shared_game = "q1";
  g.rules = all_rules().data();
  g.rule_count = static_cast<int>(all_rules().size());
  g.names = qw_setting_names().data();
  g.name_count = static_cast<int>(qw_setting_names().size());
  g.metas = qw_game_metas().data();
  g.meta_count = static_cast<int>(qw_game_metas().size());
  g.create = create;
  g.destroy = destroy;
  g.frame_seconds = frame_seconds;
  g.frame = frame;
  g.seated = seated;
  g.people = people;
  g.joined_bots = joined_bots;
  g.rest = rest;
  g.game_speed = true;  // the core's `timescale` and `fixedtime` pace the frames
  g.hash = hash;
  g.status = status;
  g.console_lines = console_lines;
  g.console = console_line;
  g.words = kQwServerWords;
  g.word_count = static_cast<int>(std::size(kQwServerWords));
  g.fill_status = fill_status;
  g.rule_now = rule_now;
  g.configured = configured;
  g.recorded_game = [](const void*) { return std::string(client::kQwRecordedGame); };
  g.plays_recording_of = [](std::string_view word) { return word == client::kQwRecordedGame; };
  g.version = 1;
  g.serve = serve;
  g.net_frame = net_frame;
  g.maps = [](const void* p, std::vector<std::string>& out) {  // `$com_maplist`
    const Game& game = *static_cast<const Game*>(p);
    out = with_repo_maps(cl::map_names(game.files(), ge::classic::content::q1_profile()),
                         game.repo_index);
  };
  g.native_node = [](void* p) { return native_node(static_cast<Game*>(p)->qw.get()); };
  g.listing = listing_protocol("qw");
  g.match_report = match_report;
  g.demo_match = demo_match;
  g.demo_game = demo_game;
  g.plain_name = [](std::string_view raw) { return ge::classic::plain_text(raw); };
  g.phase = phase;
  g.sheet = [](const void* game, int, gs::SettingsSheet& out) {
    sheet_rows(*static_cast<const Game*>(game), out);
  };
  g.tv_frame = tv_frame;
  g.tv_keyframe = tv_keyframe;
  g.tv_commands = [](const void* p, std::vector<ge::replay::PlayerCommand>& o) {
    if (const auto& m = *static_cast<const Game*>(p); m.qw && !m.coop) qw_tv_commands(*m.qw, o);
  };
  g.command_buttons = sv::kLoopButtons;
  g.command_weapons = kQwCommandWeapons;
  g.demo_pov = [](void* p, bool on, const std::string& folder, std::string&) {
    return !of(p).qw || qw_pov_set(*of(p).qw, on, folder, of(p).settings.demo_name_pov);
  };
  g.recording_done = [](void* p, std::string& f) { return qw_pov_take(of(p).qw.get(), f); };
  g.player_view = player_view;
  qw_watch_hooks(g);
  return g;
}

}  // namespace detail::qw_game

const gs::ServerGame& qw_game() {
  static const gs::ServerGame g = make();
  return g;
}

cl::ListenOptions listen_options() {
  cl::ListenOptions o;
  o.game = &qw_game();
  o.door = &qw_coop();
  return o;
}

}  // namespace shooters_edge::net
