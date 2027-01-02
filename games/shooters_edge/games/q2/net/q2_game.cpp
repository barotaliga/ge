// Quake II's dedicated server game (q2_game.hpp): the calls the server core makes (frames,
// sockets, status, the console's lines, views and the TV) and the game's table. Its settings
// are in q2_game_rules.cpp, its levels in q2_game_levels.cpp.
//
// ge:summary Quake II's dedicated server game: the core's calls, its console and its table
// ge:keywords q2-dedicated-server q2_game protocol-34 servergame console status
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/games/q2/net/q2_game.hpp"

#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/games/q2/net/q2_game_internal.hpp"
#include "shooters_edge/games/q2/server/q2_ctf.hpp"
#include "shooters_edge/net/shared_masters.hpp"

namespace shooters_edge::net {

using namespace detail::q2_game;

namespace detail::q2_game {

void destroy(void* g) {
  Game* game = static_cast<Game*>(g);
  std::vector<cp::MasterSend> out;
  std::vector<std::string> said;
  cp::masters_shutdown(game->masters, out, said);  // a public server's `shutdown`
  masters_send(*game, out);
  if (game->net) q2_net_stop(*game->net);
  delete game;
}

// `quit [reason]` and `recycle [reason]`: every player (or relay viewer) told "Server quit" or
// "Server restarted", with the reason when one was given, and the disconnect or the reconnect;
// the multiview streams' relays the same; the masters then hear `shutdown` from `destroy`.
void quit(void* g, const std::string& reason, bool restart) {
  Game& game = *static_cast<Game*>(g);
  std::string text = restart ? "Server restarted" : "Server quit";
  if (!reason.empty()) text += ": " + reason;
  text = text.substr(0, 1022) + "\n";
  if (game.relay.spawned) {
    q2_relay_farewell(game.relay, text, restart);
  } else {
    if (!game.relay.conns.empty()) q2_relay_stop(game.relay);
    if (game.net && !game.net->killed) q2_net_shutdown(*game.net, text, restart);
  }
  // Our rules end with the game's closing line (a hosted library says its own when unloaded).
  if (sv::Q2Server* q = sv::q2_of(game.rules); q != nullptr && !game.relay.spawned)
    q->console.emplace_back("==== ShutdownGame ====");
}

// `$com_maplist`'s maps: those the search path holds.
void maps(const void* g, std::vector<std::string>& out) {
  const Game& game = *static_cast<const Game*>(g);
  const ge::classic::content::Profile* q2 = ge::classic::content::find_profile("q2");
  if (q2 != nullptr) out = with_repo_maps(cl::map_names(game.files, *q2), game.repo_index);
}

// `showip`'s line for the multiview streams' TCP listener, while it is open.
void sockets(const void* g, std::vector<std::pair<std::string, ge::net::Address>>& out) {
  const Game& game = *static_cast<const Game*>(g);
  if (!game.net || !game.net->mvd.listening) return;
  const ge::net::Address& at = game.net->mvd.listener.local;
  out.emplace_back(at.family == ge::net::Family::ipv6 ? "Server TCP6" : "Server TCP", at);
}

// `net_restart` opened the game's socket again: the multiview streams' TCP listener too, at its
// address.
void reopened(void* g, ge::net::Transport& port) {
  Game& game = *static_cast<Game*>(g);
  if (!game.net) return;
  Q2Mvd& m = game.net->mvd;
  if (m.listening) {
    ge::net::tcp_close_listener(m.listener);
    m.listening = false;
  }
  if (port.kind == ge::net::TransportKind::udp) q2_mvd_listen(m, port.local);
}

double frame_seconds(const void* g) { return static_cast<const Game*>(g)->rules->sv.set.mintic; }

// A RECOVERABLE ERROR (ServerGame::drop_error): the rules stopped the map (a hosted library's
// error call: "Game Error: <its text>"), told once a map.
std::string drop_error(void* g) {
  Game& game = *static_cast<Game*>(g);
  const sv::RulesCommon& r = *game.rules;
  if (!r.map_stopped) {
    game.drop_told = false;
    return {};
  }
  if (game.drop_told || (game.net && game.net->killed)) return {};
  game.drop_told = true;
  if (const sv::NativeQ2* nq = sv::native_q2_of(game.rules); nq != nullptr) {
    const std::string e = sv::native_q2_error(*nq);
    if (!e.empty()) return "Game Error: " + e;
  }
  return r.stop_reason;
}

// Every client told `text` and dropped; the server answers nothing but rcon until the next map.
void crash(void* g, const std::string& text) {
  Game& game = *static_cast<Game*>(g);
  if (!game.net || game.net->killed) return;
  q2_net_shutdown(*game.net, text, false);
  game.net->killed = true;
}

void frame(void* g) {
  Game& game = *static_cast<Game*>(g);
  if (game.relay.spawned) return;  // no game while it relays
  std::vector<sh::Packet> moves;
  bot_moves(game, moves);
  take_host_moves(game, moves);
  game.rules.frame(moves.data(), static_cast<int>(moves.size()));
  host_tap(game.host, *game.rules);
  change_level(game);
}

int seated(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  int bots = 0;  // the bots seated, players as QuakeWorld's server counts its own
  for (int i = 1; i < sh::kMaxClients; i++)
    bots += game.bots.bots[static_cast<size_t>(i)] && game.rules->clients[i].active ? 1 : 0;
  return (game.net ? q2_net_clients(*game.net) : 0) + bots;
}

// The people on the server: every client connecting or in, players and spectators (the bots and
// the multiview recorder's own spectator hold no connection), and the window's own player on a
// match it hosts.
int people(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  return (game.host != nullptr ? 1 : 0) + (game.net ? q2_net_clients(*game.net) : 0);
}

// Those of them that are bots come over the network as a person does, and say so (`*bot`).
int joined_bots(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  int n = 0;
  for (int i = 0; game.net && i < q2_net_slots(*game.net); i++) {
    const Q2NetClient& c = game.net->clients[i];
    n += q2_held(c) && !info_get(c.userinfo, sp::kInfoBotKey).empty() ? 1 : 0;
  }
  return n;
}

// ONLY BOTS LEFT (the core's `sv_bots_rest`): the match stands until a person connects.
void rest(void* g, bool resting) {
  Game& game = *static_cast<Game*>(g);
  if (game.net) game.net->resting = resting;
}

uint64_t hash(const void* g) {
  const sv::RulesRunner& rules = static_cast<const Game*>(g)->rules;
  if (const sv::NativeQ2* ns = sv::native_q2_of(rules)) return sv::native_q2_hash(*ns);
  return sv::rules_hash(*rules);
}

// Every match here is of Quake II: the hub files its recordings under it.

// What the rules play by for the setting `name`: their own cvar's value, "" when they have none.
std::string rule_now(const void* g, const char* name) {
  const Game& game = *static_cast<const Game*>(g);
  if (!game.rules) return {};
  const ge::console::Cvar* v = game.rules->cvars.find(name);
  return v != nullptr ? v->value : std::string();
}

void fill_status(const void* g, ge::net::Status& st) {
  const Game& game = *static_cast<const Game*>(g);
  st.map = game.map->name;
  // The game (the hub draws Quake II's map and board: hub/cards.hpp), the mode by the seats, and
  // every client held with his frags and ping, as Quake II's own status answer lists them.
  st.keys.emplace_back("*game", "q2");
  if (!game.net) return;
  const Q2NetServer& s = *game.net;
  st.mode = match_mode(game.match.teams_on, false, q2_public_slots(s));
  st.max_players = q2_public_slots(s);
  // Capture the flag: each player's side, and a side's captures as its score.
  const sv::Q2Server* own = sv::q2_of(game.rules);  // null: a mod's own rules, which tell neither
  const bool ctf = own != nullptr && sv::ctf_on(*own);
  if (ctf) {
    st.mode = "ctf";
    st.teams.push_back({.name = "red", .score = own->ctf.captures[0]});
    st.teams.push_back({.name = "blue", .score = own->ctf.captures[1]});
  }
  const auto more = [&](int slot, ge::net::StatusPlayer& p) {
    if (own == nullptr) return;
    const double in_game = own->level_time - own->clients[slot].entered_at;
    p.minutes = static_cast<uint16_t>(std::clamp(in_game / 60.0, 0.0, 9999.0));
    if (!ctf) {
      p.team = q2_match_team(game.match, slot);
      return;
    }
    const sv::CtfSide side = sv::ctf_side(*own, slot);
    if (side == sv::CtfSide::none)
      p.flags |= ge::net::kPlayerSpectator;
    else
      p.team = side == sv::CtfSide::red ? "red" : "blue";
  };
  for (int i = 0; i < q2_net_slots(s); i++) {
    const Q2NetClient& c = s.clients[i];
    if (!q2_held(c)) continue;
    ge::net::StatusPlayer p;
    p.name = c.name;
    p.score = static_cast<int32_t>(game.rules->world.clients[i].numbers.frags);
    p.ping_ms = static_cast<uint16_t>(std::clamp(c.ping_ms, 0, 9999));
    p.flags = static_cast<uint8_t>(
        (c.spectator ? ge::net::kPlayerSpectator : 0) |
        (info_get(c.userinfo, sp::kInfoBotKey).empty() ? 0 : ge::net::kPlayerBot));
    more(i, p);
    st.players.push_back(std::move(p));
  }
  for (int i = 1; i < sh::kMaxClients; i++) {  // the bots, seated with no connection
    const bots::SeatBot* b = game.bots.bots[static_cast<size_t>(i)].get();
    if (b == nullptr || !game.rules->clients[i].active) continue;
    ge::net::StatusPlayer p;
    p.name = b->name;
    p.score = static_cast<int32_t>(game.rules->world.clients[i].numbers.frags);
    p.flags = ge::net::kPlayerBot;
    more(i, p);
    st.players.push_back(std::move(p));
  }
  if (!ctf) status_teams(st);  // a team match's sides
}

bool serve(void* g, ge::net::Transport& port, std::string& error) {
  Game& game = *static_cast<Game*>(g);
  game.masters.family = cp::MasterFamily::q2;  // setmaster may come before the first frame
  game.net = std::make_unique<Q2NetServer>();
  // The web files opened first, so the connect answer names their address. Their gate is the
  // channel's, and a map out of an archive stays off the web as it stays off the channel for a
  // client the server cannot tell its archive to.
  if (game.cfg.web.port > 0) {
    const Q2NetConfig* cfg = &game.net->cfg;
    ge::classic::content::WebServe ws;
    ws.game_folder = game.folder;
    ws.base_folder = "baseq2";
    ws.kinds = ge::classic::content::quake2_web_kinds();
    ws.allowed = [cfg](const std::string& path) {
      ge::vfs::ArchiveOrigin origin;
      return q2_download_allowed_path(*cfg, path) &&
             !(path.rfind("maps/", 0) == 0 && cfg->file_origin && cfg->file_origin(path, &origin));
    };
    if (!gs::web_files_open(game.web, game.cfg.web, ge::net::ipv4(0, 0, 0, 0, 0),
                            ge::classic::content::web_serve_lookup(game.files, std::move(ws)),
                            error))
      return false;
    game.cfg.web_url = game.web.url;
    game.cfg.web_pin = game.web.pin;
  }
  if (!q2_net_start(*game.net, game.rules, port, game.cfg, error)) return false;
  if (game.host != nullptr) {  // the window's player: slot 0, a seat with no connection
    game.net->local_seat = 0;
    game.net->local_tap = host_tap;
    game.net->local_print = host_print;
    game.net->local_ctx = game.host;
  }
  for (std::string& line : game.said) game.net->log.push_back(std::move(line));
  game.said.clear();
  gs::ban_file_read(game.net->bans, game.cfg.ban_file, game.cfg.unix_time(),
                    &game.net->cfg.ban_mode);
  mvd_limits(game.cfg, game.net->mvd.cfg);
  game.net->mvd.log = [&game](const std::string& line) { game.net->log.push_back(line); };
  game.net->nextserver = [&game](int32_t count) { next_server(game, count); };
  if (port.kind == ge::net::TransportKind::udp) q2_mvd_listen(game.net->mvd, port.local);
  game.port = &port;
  game.relay.log = [&game](const std::string& line) { game.net->log.push_back(line); };
  game.relay.spot = [&game](const std::string& name, float origin[3], float angles[3],
                            int32_t& checksum, std::string& why) {
    std::unique_ptr<cl::LoadedMap> m = cl::load_remixed_map(game.files, name, &game.remix, why);
    if (!m) return false;
    checksum = sv::q2_map_checksum(m->file);
    const ge::bsp::Entity* best = nullptr;
    for (const char* kind :
         {"info_player_intermission", "info_player_deathmatch", "info_player_start"}) {
      for (const ge::bsp::Entity& e : m->bsp.map.entities)
        if (e.get("classname") == kind) {
          best = &e;
          break;
        }
      if (best != nullptr) break;
    }
    if (best != nullptr) {
      std::sscanf(best->get("origin").c_str(), "%f %f %f", &origin[0], &origin[1], &origin[2]);
      if (!best->get("angles").empty())
        std::sscanf(best->get("angles").c_str(), "%f %f %f", &angles[0], &angles[1], &angles[2]);
      else
        angles[1] = static_cast<float>(std::atof(best->get("angle").c_str()));
    }
    return true;
  };
  if (game.logins_wanted) {
    game.login = std::make_unique<Q2Login>();
    game.login->game = game.base;
    if (!q2_login_open(*game.login, *game.net, game.login_set, game.accounts, game.account_link,
                       game.unix_us, error))
      return false;
    game.login->logins.signer = game.signer;
  }
  q2_votes_open(game.votes, *game.net);  // after the logins: their hook runs first
  q2_match_open(game.match, *game.net, game.rules, game.match_cfg);  // its words before the votes'
  if (game.host != nullptr && game.match.on) {  // the window's: its own settings, its player seated
    game.match.lobby.settings.min_players = game.host->lobby_settings.min_players;
    game.match.lobby.settings.countdown_s = game.host->lobby_settings.countdown_s;
    game.host->seats = &game.match.lobby;
  }
  game.match.votes = &game.votes.book;
  if (game.login) game.match.logins = &game.login->logins;  // a report's accounts
  return true;
}

void net_frame(void* g, int64_t now_us) {
  Game& game = *static_cast<Game*>(g);
  game.now_s = static_cast<double>(now_us) / 1e6;
  if (game.relay.spawned) {  // relay mode: the port is the relay's
    if (!game.relayed) {
      q2_net_shutdown(*game.net, "Server restarted\n", true);
      game.relayed = true;
    }
    q2_relay_frame(game.relay, now_us);
    return;
  }
  game.net->local_moves.clear();
  if (!game.net->resting) {  // resting, the bots think nothing either
    bot_moves(game, game.net->local_moves);
    take_host_moves(game, game.net->local_moves);
  }
  q2_net_frame(*game.net, now_us);
  gs::web_files_frame(game.web, game.now_s);
  if (!game.relay.conns.empty()) q2_relay_frame(game.relay, now_us);
  const double now_s = static_cast<double>(now_us) / 1e6;
  for (const ge::net::Address& from : game.net->acks) cp::masters_heard(game.masters, from, now_s);
  game.net->acks.clear();
  if (!cp::masters_started(game.masters)) {  // the first round 5 s on
    cp::masters_start(game.masters, cp::MasterFamily::q2, now_s);
  }
  if (!game.net->killed) {  // `killserver`: no heartbeats until the next map
    std::vector<cp::MasterSend> out;
    if (!game.shared_masters.empty())
      cp::set_masters(game.masters, std::exchange(game.shared_masters, {}), cp::resolve_master,
                      game.net->log, out);
    cp::masters_frame(
        game.masters, now_s, 0, [&] { return q2_status_text(*game.net); }, true, out,
        game.net->log);
    masters_send(game, out);
  }
  step_map_repo_index(game.repo_index, game.repo, now_s);
  q2_votes_frame(game.votes);
  q2_match_frame(game.match, game.map ? game.map->name : std::string(), now_s);
  change_level(game);
  match_log_frame(game);
  if (game.login) q2_login_frame(*game.login);
}

// The broadcast (q2_game_tv.hpp): the match as the multiview stream while our own rules play it on
// the network, then every player's state.
Q2TvSource tv_source(const Game& game) {
  Q2TvSource from;
  if (game.net == nullptr || game.net->game == nullptr) return from;
  from.wire = &game.net->cfg.wire;
  for (int i = 0; i < sh::kMaxClients; i++)
    from.capture.moves[i] = &game.net->game->players[i].move;
  from.frame = q2_net_frame(*game.net);
  return from;
}
void tv_frame(const void* g, std::vector<uint8_t>& out) {
  const Game& game = *static_cast<const Game*>(g);
  q2_tv_frame_out(game.tv, *game.rules, tv_source(game), out);
}
void tv_keyframe(const void* g, std::vector<uint8_t>& out) {
  const Game& game = *static_cast<const Game*>(g);
  q2_tv_keyframe_out(game.tv, *game.rules, tv_source(game), out);
}

// A name `dumpents` may write under entdumps/: `\\` as `/`, `.` and `..` parts and stray slashes
// gone, anything not printable ASCII as `_`.
std::string dump_name(const std::string& typed) {
  std::string path;
  for (char ch : typed) path += ch == '\\' ? '/' : ch;
  std::string out, part;
  for (size_t i = 0; i <= path.size(); i++) {
    if (i == path.size() || path[i] == '/') {
      if (!part.empty() && part != "." && part != "..") out += (out.empty() ? "" : "/") + part;
      part.clear();
      continue;
    }
    const auto c = static_cast<unsigned char>(path[i]);
    part += c < 32 || c > 126 ? '_' : path[i];
  }
  return out;
}

bool iequal_tail(const std::string& s, const char* tail) {
  const size_t n = std::strlen(tail);
  if (s.size() < n) return false;
  for (size_t i = 0; i < n; i++) {
    char a = s[s.size() - n + i];
    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
    if (a != tail[i]) return false;
  }
  return true;
}

// Lines the server's console prints, from a multi-line answer.
void print_lines(Game& game, const std::string& text) {
  std::vector<std::string>& to = game.net ? game.net->log : game.said;
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = text.find('\n', at);
    to.push_back(text.substr(at, end == std::string::npos ? std::string::npos : end - at));
    if (end == std::string::npos) break;
    at = end + 1;
  }
}

// A console line the server core does not know: the endpoint's admin words (status, kick, the
// lists), `listmaps`, `gamemode`, then the rules' own (map, gamemap, say, settings).
bool console_line(void* g, const std::string& line) {
  Game& game = *static_cast<Game*>(g);
  std::string answer;
  {  // the relay's words (its own mvdrecord and mvdstop once relay mode runs)
    const std::vector<std::string> rw = q2_words(line);
    if (game.net && !rw.empty() && rw[0].rfind("mvd", 0) == 0 &&
        (game.relay.spawned ||
         (rw[0] != "mvdrecord" && rw[0] != "mvdstop" && rw[0] != "mvdstuff")) &&
        q2_relay_command(game.relay, rw, line, game.port, game.now_s, answer)) {
      print_lines(game, answer);
      return true;
    }
  }
  const bool was_up = game.net && !game.net->killed;
  if (game.net && q2_admin(*game.net, line, answer)) {
    if (was_up && game.net->killed) {  // killserver: a public server's masters hear `shutdown`
      std::vector<cp::MasterSend> out;
      std::vector<std::string> said;
      cp::masters_shutdown(game.masters, out, said);
      masters_send(game, out);
    }
    print_lines(game, answer);
    return true;
  }
  const std::vector<std::string> w = q2_words(line);
  if (w.empty()) return true;
  // The file words (shooters_edge/classic/content/fs_words.hpp).
  if (w[0] == "path") {
    print_lines(game, ge::classic::content::search_path_text(game.files, true));
    return true;
  }
  if (w[0] == "fs_restart") {
    const ge::classic::content::Profile* q2 = ge::classic::content::find_profile("q2");
    std::string why;
    if (q2 == nullptr || !cl::open_game_dir(game.root, game.folder, game.files, why, *q2)) {
      print_lines(game, "The game's files could not be opened again: " + why + "\n");
      return true;
    }
    print_lines(game, ge::classic::content::fs_restart_text(game.files));
    return true;
  }
  if (std::string out; save_words(game, w, out)) {
    print_lines(game, out);
    return true;
  }
  if (std::string out; ge::classic::content::fs_command(game.files, w, out)) {
    print_lines(game, out);
    return true;
  }
  if (w[0] == "setmaster" || w[0] == "heartbeat") {
    if (!game.net) {  // only a server on the network has masters
      print_lines(game, "Only dedicated servers use masters.\n");
      return true;
    }
    if (w[0] == "heartbeat") {
      cp::force_heartbeat(game.masters);
      return true;
    }
    game.shared_masters.clear();
    std::vector<cp::MasterSend> out;
    cp::set_masters(game.masters, {w.begin() + 1, w.end()}, cp::resolve_master, game.net->log, out);
    masters_send(game, out);
    return true;
  }
  if (w[0] == "listmasters") {
    print_lines(game, cp::masters_list_text(game.masters, game.net ? game.net->now : 0,
                                            game.net && !game.net->killed));
    return true;
  }
  if (w[0] == "sv_running" || w[0] == "sv_paused") {  // the server's state, read-only
    const bool running = game.net == nullptr || !game.net->killed;
    print_lines(game, w.size() > 1 ? w[0] + " is read-only: only the game sets it\n"
                                   : "\"" + w[0] + "\" is \"" +
                                         (w[0] == "sv_paused" ? "0"
                                          : running           ? "2"
                                                              : "0") +
                                         "\"\n");
    return true;
  }
  if (w[0] == "dumpents") {  // the map's entity text, as loaded, to entdumps/<name>.ent
    if (!game.map || game.map->bsp.map.entity_text.empty()) {
      print_lines(game, "No map loaded.\n");
      return true;
    }
    if (w.size() != 2) {
      print_lines(game, "Usage: dumpents <filename>\n");
      return true;
    }
    std::string name = dump_name(w[1]);
    if (name.empty()) {
      print_lines(game, "Couldn't open " + w[1] + ": Invalid quake path\n");
      return true;
    }
    if (name.size() < 4 || !iequal_tail(name, ".ent")) name += ".ent";
    const std::filesystem::path path =
        std::filesystem::path(ge::classic::content::kept_path(game.files.folder)) / "entdumps" /
        name;
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::FILE* f = std::fopen(path.string().c_str(), "wb");
    const std::string& text = game.map->bsp.map.entity_text;
    if (f == nullptr) {
      print_lines(game, "Couldn't open entdumps/" + name + ": " + std::strerror(errno) + "\n");
      return true;
    }
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    std::fclose(f);
    print_lines(game, ok ? "Dumped entity string to entdumps/" + name + "\n"
                         : "Couldn't write entdumps/" + name + "\n");
    return true;
  }
  if (w[0] == "bsplist") {  // the map held: its size, and with any word its counts
    if (!game.map || !game.map->from_file || (game.net && game.net->killed)) {
      print_lines(game, "BSP cache is empty\n");
      return true;
    }
    const ge::bsp::Map& m = game.map->bsp.map;
    const std::string name = "maps/" + game.map->name + ".bsp";
    const size_t bytes = game.map->file.size();
    char row[160];
    std::string out = "------------------\n";
    std::snprintf(row, sizeof row, "%8zu : %s (1 refs)\n", bytes, name.c_str());
    out += row;
    if (w.size() > 1) {
      const std::pair<size_t, const char*> counts[] = {{m.brush_sides.size(), "brushsides"},
                                                       {m.planes.size(), "planes"},
                                                       {m.nodes.size(), "nodes"},
                                                       {m.leaves.size(), "leafs"},
                                                       {m.leaf_brushes.size(), "leafbrushes"},
                                                       {m.models.size(), "models"},
                                                       {m.brushes.size(), "brushes"},
                                                       {m.entity_text.size(), "entitychars"},
                                                       {m.areas.size(), "areas"},
                                                       {m.area_portals.size(), "areaportals"}};
      for (const auto& [n, label] : counts) {
        std::snprintf(row, sizeof row, "%8zu : %s\n", n, label);
        out += row;
      }
      if (m.clusters > 0) {
        std::snprintf(row, sizeof row, "%8d : clusters\n", m.clusters);
        out += row;
      }
      const uint32_t sum = sv::q2_map_checksum(game.map->file);
      std::snprintf(row, sizeof row, "Checksum : %s%x\n", sum != 0 ? "0x" : "", sum);
      out += row;
      out += "------------------\n";
    }
    std::snprintf(row, sizeof row, "Total resident: %zu\n", bytes);
    print_lines(game, out + row);
    return true;
  }
  if (w[0] == "listmaps") {
    const ge::classic::content::Profile* q2 = ge::classic::content::find_profile("q2");
    std::string list;
    for (const std::string& m : with_repo_maps(cl::map_names(game.files, *q2), game.repo_index))
      list += m + "\n";
    print_lines(game, list.empty() ? "No maps found.\n" : list);
    return true;
  }
  if (w[0] == "gamemode") {  // the mode the next map is played in
    static const char* const kModes[][2] = {
        {"dm", "deathmatch"}, {"coop", "coop"}, {"sp", "single player"}};
    if (w.size() < 2 || w[1] == "?") {
      const std::string now = game.rules->cvars.find("deathmatch")->on() ? "dm"
                              : game.rules->cvars.find("coop")->on()     ? "coop"
                                                                         : "sp";
      print_lines(game, "gamemode: " + now + (game.mode.empty() ? "" : ", next map " + game.mode) +
                            "\nUsage: gamemode <dm|coop|sp|?>\n");
      return true;
    }
    for (const auto& [word, name] : kModes)
      if (w[1] == word) {
        game.mode = word;
        print_lines(game, std::string("gamemode: the next map is played in ") + name + "\n");
        return true;
      }
    print_lines(game, "Usage: gamemode <dm|coop|sp|?>\n");
    return true;
  }
  const std::string asked = game.rules->pending_map;
  const bool taken = game.rules.console(line);
  if (game.rules->pending_map != asked) game.typed_map = game.rules->pending_map;
  return taken;
}

// What the server printed since the last call: the endpoint's lines (joins, drops, refusals, bans,
// the maps mended), then the rules' (a new map's from its first). The dedicated server prints them
// and adds them to `sv_log_file`.
void console_lines(void* g, std::vector<std::string>& out) {
  Game& game = *static_cast<Game*>(g);
  std::vector<std::string>& endpoint = game.net ? game.net->log : game.said;
  for (std::string& line : endpoint) out.push_back(std::move(line));
  endpoint.clear();
  if (game.net && game.net->pov) {  // every player's own recording: files it could not write
    for (std::string& line : game.net->pov->files.errors) out.push_back(std::move(line));
    game.net->pov->files.errors.clear();
  }
  if (!game.rules) return;
  const sv::RulesCommon& now = *game.rules;
  if (&now != game.told_rules || game.told > now.console.size()) {
    game.told_rules = &now;
    game.told = 0;
  }
  for (; game.told < now.console.size(); game.told++) out.push_back(now.console[game.told]);
}

void player_view(const void* g, int player, std::vector<uint8_t>& out) {
  out.clear();
  q2_player_view(*static_cast<const Game*>(g)->rules, player, out);
}

}  // namespace detail::q2_game

namespace detail::q2_game {

// The players' commands the rules ran in the last frame, for the recording's commands track:
// Quake II's own button bits (a jump is an up move), the weapon in hand on each, and a shot of
// the frame on its last command holding attack (else its last).
void tv_commands(const void* g, std::vector<ge::replay::PlayerCommand>& out) {
  const Game& game = *static_cast<const Game*>(g);
  if (!game.rules) return;
  const size_t first = out.size();
  q2_ran_commands(game.rules, out);
  const sv::Q2Server* q = sv::q2_of(game.rules);
  if (q == nullptr) return;
  int shooter[sh::kMaxClients];
  std::fill(std::begin(shooter), std::end(shooter), -1);
  for (size_t i = first; i < out.size(); ++i) {
    const ge::replay::PlayerCommand& c = out[i];
    if (c.player >= static_cast<uint32_t>(sh::kMaxClients)) continue;
    const int prev = shooter[c.player];
    if (prev < 0 || (c.buttons & 1u) != 0 || (out[static_cast<size_t>(prev)].buttons & 1u) == 0)
      shooter[c.player] = static_cast<int>(i);
  }
  for (size_t slot = 0; slot < size_t(sh::kMaxClients); ++slot) {
    const sv::Q2Player& p = q->players[slot];
    const bool shot = p.shots_made != game.shots_told[slot];
    game.shots_told[slot] = p.shots_made;
    if (shot && shooter[slot] >= 0 && p.shot_weapon >= 0)
      out[static_cast<size_t>(shooter[slot])].fired = static_cast<uint32_t>(p.shot_weapon + 1);
  }
}

// The match's phase (sv_lobby), else the match: what the core's features act on (sv_autorecord
// records each match from its first frame to its last).
gs::LobbyPhase phase(const void* g) {
  const Game& game = *static_cast<const Game*>(g);
  return game.match.on ? game.match.lobby.phase : gs::LobbyPhase::match;
}

}  // namespace detail::q2_game

const gs::ServerGame& q2_game() { return make(); }

}  // namespace shooters_edge::net
