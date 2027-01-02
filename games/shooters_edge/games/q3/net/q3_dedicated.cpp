// Quake III Arena's dedicated server (q3_dedicated.hpp): the served match as the server core's
// game: its frame, the console's lines, the status and the match report.
//
// ge:summary Quake III Arena's dedicated server: the served match as the server core's game
// ge:keywords q3 dedicated server-game settings status sv_lanforcerate vminfo vmprofile
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooter/hull.hpp"

#include "replay/metadata.hpp"
#include "shooters_edge/games/q3/client/q3_metadata.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated_internal.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/net/tally.hpp"

namespace shooters_edge::net {

using namespace detail::q3_dedicated;

namespace detail::q3_dedicated {

// What the served match left for its owner since the last look.
void drain(Game& g) {
  // A line run may ask for more (a map's start runs frames); each is taken once.
  for (int rounds = 0; rounds < 4 && !g.serve.asked.empty(); rounds++) {
    const std::vector<std::string> asked = std::move(g.serve.asked);
    g.serve.asked.clear();
    for (const std::string& lines : asked)  // a vote's line may hold several
      run_line(g, lines, [&g](std::string_view one) {
        if (q3_serve_rules_take(g.serve, one)) return;
        g.said.push_back("The rules asked for \"" + std::string(one) +
                         "\", which this server does not run.");
      });
  }
  say_lines(g, g.serve.printed);
  g.serve.printed.clear();
  q3_serve_settings_told(g.serve);
}

// The masters named now, told this server is up when it is time (gen3/masters.hpp).
void beat(Game& g, int64_t now_us, bool force) {
  if (g.serve.host.socket == &g.idle) return;  // offline: no master is so much as looked up
  std::vector<std::string> names(g.set.masters.begin(), g.set.masters.end());
  names.insert(names.end(), g.shared_masters.begin(), g.shared_masters.end());
  ge::gen3::masters_beat(g.masters,
                         {.names = names,
                          .port = kQ3MasterPort,
                          .game_word = kQ3HeartbeatWord,
                          .listed = g.set.listed,
                          .clients = ge::gen3::server_people(g.serve.host.end),
                          .max_clients = g.config.host.server.max_clients,
                          .force = force},
                         *g.serve.host.socket, now_us, g.said);
}

// What the owner of a server nobody plays at reads on its console: the lines every player is told
// (joins, votes, team changes) and, from the match's log, the kills, the end and the scores, which
// players are shown rather than told. The log's other lines are the log file's (`g_log`).
void say_told(Game& g, std::string_view fresh_log) {
  std::vector<std::string>& told = g.serve.host.end.told_all;
  for (const std::string& line : told) {
    if (!line.starts_with("print ")) continue;
    std::string_view words = std::string_view(line).substr(6);
    if (words.starts_with('"')) words.remove_prefix(1);
    if (words.ends_with('"')) words.remove_suffix(1);
    sv::console_told(g.told_part, words, g.said);
  }
  told.clear();
  constexpr size_t kStamp = 7;  // "  1:23 "
  while (!fresh_log.empty()) {
    const size_t end = std::min(fresh_log.find('\n'), fresh_log.size());
    std::string_view line = fresh_log.substr(0, end);
    fresh_log.remove_prefix(std::min(end + 1, fresh_log.size()));
    if (line.size() <= kStamp) continue;
    line.remove_prefix(kStamp);
    for (const std::string_view kind : {"Kill: ", "Exit: ", "red:", "score: "})
      if (line.starts_with(kind)) g.said.push_back(std::string(line) + sv::kToldMark);
  }
}

void pass(Game& g, int64_t now_us) {
  g.now_s = double(now_us) / 1e6;
  Q3ServerConfig& told = g.serve.host.end.config;  // the settings the end reads as they stand
  // Standing under a window's menu, nobody's silence counts against them (q3_serve.hpp).
  ge::gen3::server_settings_apply(g.set, g.serve.paused, told);
  told.single_player_active = g.single_player;
  told.keep_told_all = true;
  g.serve.config.keywords = g.set.keywords;
  g.serve.host.end.game_folder = g.mod;
  // The level clock is 32 bits of milliseconds: well before it runs out everyone is let go and
  // the next map starts it from nothing.
  if (g.serve.running && g.serve.time > ge::gen3::kServerClockEndMs) {
    ge::gen3::server_empty(g.serve.host.end, "Restarting server due to time wrapping", g.said);
    g.serve.time = 0;
    next_map(g);
  }
  if (g.set.kill) {
    ge::gen3::server_empty(g.serve.host.end, "Server was killed.", g.said);
    g.cvars.set("sv_killserver", "0", con::Source::local);
  }
  // Resting or standing under a window's menu, no brain runs either.
  const bool bots_think = g.own_bots && !g.serve.resting && !g.serve.paused;
  g.bots.commands.clear();
  take_remix_words(g, g.serve.running);
  // `sv_physics` changed during a map: the players move by it from this frame, their windows told.
  if (g.serve.running && g.level && !g.serve.game->module &&
      sv::q3_read_feel(g.cvars, g.serve.game->set)) {
    g.level->tracer->set_rules(sv::q3_trace_rules(g.serve.game->set));
    q3_serve_settings_told(g.serve);
  }
  if (g.serve.running &&
      std::exchange(g.serve.voice.told, g.serve.voice.set.on) != g.serve.voice.set.on)
    q3_serve_settings_told(g.serve);
  if (bots_think) q3_serve_bots_before(g.bots, g.serve, now_us);
  g.serve.bot_commands = g.bots.commands;
  q3_serve_frame(g.serve, now_us);
  g.serve.bot_commands = {};
  repo_step(g);
  step_map_repo_index(g.repo_index, g.repo, g.now_s);
  if (bots_think) {
    q3_serve_bots_after(g.bots, g.serve);
    for (std::string& line : std::exchange(g.bots.said, {})) g.said.push_back(std::move(line));
  }
  if (std::exchange(g.map_start_due, false) && g.serve.running && !g.set.map_start.empty()) {
    const std::string lines = g.set.map_start;  // a line of it may set it anew
    run_line(g, lines, [&g](std::string_view one) { q3_serve_console(g.serve, std::string(one)); });
  }
  if (g.serve.game) sv::q3_settle_settings(g.cvars, g.serve.game->set);
  if (g.serve.paused != (g.cvars.find("sv_paused")->integer() != 0))
    g.cvars.set("sv_paused", g.serve.paused ? "1" : "0", con::Source::code);
  const std::string& log = g.serve.game->log;
  const size_t logged =
      g.log.of == g.serve.game.get() && g.log.at <= log.size() ? g.log.at : size_t(0);
  ge::gen3::keep_match_log(g.log, g.serve.game.get(), log, g.said);
  say_told(g, std::string_view(log).substr(logged));
  drain(g);
  ge::gen3::server_run_rcons(g.serve.host.end, g.said,
                             [&g](const std::string& line) { return console_line(&g, line); });
  for (std::string& line : std::exchange(g.serve.host.end.channel_notes, {}))
    g.said.push_back(std::move(line));
  beat(g, now_us, std::exchange(g.desk.beat_asked, false));
}

}  // namespace detail::q3_dedicated

namespace detail::q3_dedicated {

bool serve(void* game, ge::net::Transport& port, std::string& error) {
  Game& g = of(game);
  if (g.open) return true;
  return open_on(g, port, error);
}

double frame_seconds(const void*) { return double(kPassUs) / 1e6; }

void net_frame(void* game, int64_t now_us) {
  Game& g = of(game);
  if (g.open) pass(g, now_us);
}

void frame(void* game) {
  Game& g = of(game);
  if (!g.open) return;
  g.clock_us += kPassUs;
  pass(g, g.clock_us);
}

// Players and bots: the bots (the server's own and a mod's) sit in slots no client holds.
int seated(const void* game) {
  const Game& g = of(game);
  return ge::gen3::server_people(g.serve.host.end) + std::popcount(g.serve.host.end.bots);
}

// The people: every connected client is one (a bot holds no client's slot).
int people(const void* game) { return ge::gen3::server_people(of(game).serve.host.end); }

// Those of them that are bots come over the network as a person does, and say so (`*bot`).
int joined_bots(const void* game) {
  const Game& g = of(game);
  const auto& slots = g.serve.host.end.slots;
  const sv::Q3Game* played = g.serve.game.get();
  int n = 0;
  for (size_t i = 0; played != nullptr && i < slots.size() && i < std::size(played->user_info); i++)
    n += slots[i].state >= Q3SlotState::connected &&
                 !ge::gen3::info_get(played->user_info[i], ge::classic::protocol::kInfoBotKey)
                      .empty()
             ? 1
             : 0;
  return n;
}

// ONLY BOTS LEFT (the core's `sv_bots_rest`): the match stands until a person connects.
void rest(void* game, bool resting) { of(game).serve.resting = resting; }

// The core's game speed: its `timescale` told to the clients in the system info when it moves.
void speed(void* game, const ge::loop::GameSpeed& now) {
  Q3Serve& serve = of(game).serve;
  if (serve.timescale == now.timescale) return;
  serve.timescale = now.timescale;
  q3_serve_settings_told(serve);
}

// `sv_maxclients` taken at a map change: the end's slots, the rules' count and the server info.
bool set_seats(void* game, int seats, std::string& error) {
  Game& g = of(game);
  if (!q3_server_set_seats(g.serve.host.end, seats, error)) return false;
  g.config.host.server.max_clients = seats;
  g.serve.config.host.server.max_clients = seats;
  if (g.serve.game != nullptr) g.serve.game->set.max_clients = seats;
  g.cvars.set("sv_maxclients", std::to_string(seats), con::Source::code);  // what a mod reads
  q3_serve_settings_told(g.serve);
  return true;
}

uint64_t hash(const void* game) {
  const Game& g = of(game);
  uint64_t h = 1469598103934665603ull;
  const auto fold = [&h](const void* bytes, size_t size) {
    const auto* p = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < size; i++) h = (h ^ p[i]) * 1099511628211ull;
  };
  const Q3Serve& s = g.serve;
  fold(&s.time, sizeof s.time);
  fold(&s.frames, sizeof s.frames);
  fold(&g.maps_served, sizeof g.maps_served);
  if (!s.running) return h;
  for (int n = 0; n < s.game->set.max_clients; n++) {
    const sv::Q3Client& c = s.game->clients[n];
    if (c.pers.connected == sv::Q3Connected::no) continue;
    fold(c.ps.origin, sizeof c.ps.origin);
    fold(c.ps.velocity, sizeof c.ps.velocity);
    fold(c.ps.stats, sizeof c.ps.stats);
    fold(c.ps.persistant, sizeof c.ps.persistant);
  }
  return h;
}

const char* mode_of(int32_t game_type) {
  switch (game_type) {
    case gc::kQ3GameTournament:
      return "duel";
    case gc::kQ3GameTeam:
      return "tdm";
    case gc::kQ3GameCaptureTheFlag:
      return "ctf";
    case gc::kQ3GameOneFlag:
      return "oneflag";
    case gc::kQ3GameObelisk:
      return "overload";
    case gc::kQ3GameHarvester:
      return "harvester";
    default:
      return "ffa";
  }
}

// Every match here is of Quake III: the hub files its recordings under it.

// The core's settings moved while the server runs: the ones the match reads of them, in force at
// once and told to the clients. The rules' own came line by line (console_line).
bool configured(void* game, const gs::ServerConfig& c, std::string&) {
  Game& g = of(game);
  if (c.password != g.told.password) g.cvars.set("g_password", c.password, con::Source::local);
  g.serve.host.end.config.rcon_password = c.rcon_password;
  if (c.cheats != g.told.cheats) g.serve.game->set.cheats = c.cheats != 0;
  g.serve.config.host_name = c.hostname;
  g.set.timeout_s = static_cast<int32_t>(c.timeout_s);
  for (std::string& line : settings_for_the_next_start(g.told, c))
    g.said.push_back(std::move(line));
  g.told = c;
  g.serve.tell_watched = c.demo_inputs != 0;
  if (g.serve.running) q3_serve_settings_told(g.serve);
  return true;
}

// What the rules play by for the setting `name`: their own cvar's value, "" when they have none.
std::string rule_now(const void* g, const char* name) {
  const con::Cvar* v = of(g).cvars.find(name);
  return v != nullptr ? v->value : std::string();
}

void fill_status(const void* game, ge::net::Status& st) {
  const Game& g = of(game);
  const Q3Serve& s = g.serve;
  st.map = g.level ? g.level->name : g.first_map;
  st.keys.emplace_back("*game", "q3");
  st.max_players = g.config.host.server.max_clients;
  st.mode = board_mode(mode_of(s.game->set.game_type), st.max_players);
  st.locked = !s.game->set.password.empty();
  if (!s.running) return;
  const bool teams = s.game->set.game_type >= gc::kQ3GameTeam;
  if (teams) {
    st.teams.push_back({.name = "red", .score = s.game->level.team_scores[gc::kQ3TeamRed]});
    st.teams.push_back({.name = "blue", .score = s.game->level.team_scores[gc::kQ3TeamBlue]});
  }
  const Q3ServerEnd& end = s.host.end;
  for (size_t n = 0; n < end.slots.size() && int(n) < s.game->set.max_clients; n++) {
    const sv::Q3Client& c = s.game->clients[n];
    if (end.slots[n].state < Q3SlotState::connected || c.pers.connected == sv::Q3Connected::no)
      continue;
    ge::net::StatusPlayer p;
    p.name = c.pers.name;
    p.score = c.ps.persistant[gc::kQ3PersScore];
    p.ping_ms = uint16_t(std::clamp(c.ps.ping, 0, 999));
    p.minutes = uint16_t(std::clamp((s.game->level.time - c.pers.enter_time) / 60000, 0, 9999));
    if (teams && c.sess.team == gc::kQ3TeamRed) p.team = "red";
    if (teams && c.sess.team == gc::kQ3TeamBlue) p.team = "blue";
    const bool says_bot =
        !ge::gen3::info_get(s.game->user_info[n], ge::classic::protocol::kInfoBotKey).empty();
    p.flags = uint8_t((bot_in(g, int(n)) || says_bot ? ge::net::kPlayerBot : 0) |
                      (c.sess.team == gc::kQ3TeamSpectator ? ge::net::kPlayerSpectator : 0));
    st.players.push_back(std::move(p));
  }
}

// Warm-up until the rules start the match, the scores once they end it: what the core's features
// act on (sv_autorecord keeps each match from its first frame to its last).
gs::LobbyPhase phase(const void* game) { return q3_serve_phase(of(game).serve); }

bool played(const sv::Q3Client& c) {
  return c.pers.connected == sv::Q3Connected::yes && c.sess.team != gc::kQ3TeamSpectator;
}

// The match's report, once, at the frame its scores come up: everyone who played with their
// score and deaths, the sides' scores in a team game.
bool match_report(void* game, ge::net::MatchReport& out) {
  Game& g = of(game);
  const Q3Serve& s = g.serve;
  const bool over = s.running && s.game->level.intermission_time != 0;
  if (!over) g.reported = false;
  if (!over || g.reported) return false;
  g.reported = true;
  const sv::Q3Game& rules = *s.game;
  const bool teams = rules.set.game_type >= gc::kQ3GameTeam;
  out.mode = mode_of(rules.set.game_type);
  out.map = g.level ? g.level->name : g.first_map;
  out.duration_ms = rules.level.intermission_time - rules.level.start_time;
  if (teams) {
    out.teams.push_back({"red", rules.level.team_scores[gc::kQ3TeamRed], 0});
    out.teams.push_back({"blue", rules.level.team_scores[gc::kQ3TeamBlue], 0});
  }
  for (int n = 0; n < rules.set.max_clients; n++) {
    const sv::Q3Client& c = rules.clients[size_t(n)];
    if (!played(c)) continue;
    ge::net::ReportPlayer p;
    p.name = c.pers.name;
    if (teams) p.team = c.sess.team == gc::kQ3TeamRed ? "red" : "blue";
    p.score = p.frags = c.ps.persistant[gc::kQ3PersScore];
    p.deaths = c.ps.persistant[gc::kQ3PersKilled];
    p.seconds = (rules.level.intermission_time - c.pers.enter_time) / 1000;
    p.ping_avg = std::clamp(c.ps.ping, 0, 999);
    out.players.push_back(std::move(p));
  }
  return true;
}

// That match in the standard's words (docs/demo-metadata), asked in the frame of its report: the
// medals and the captures the players' states count, for the players the report named.
void demo_game(const void* game, ge::replay::metadata::Demo& demo) {
  const Game& g = of(game);
  demo.game = client::kQ3RecordedGame;
  if (!g.mod.empty()) demo.mod.emplace().id = g.mod;
}

void demo_match(const void* game, const ge::net::MatchReport& r, ge::replay::metadata::Demo& demo,
                ge::replay::metadata::Match& match) {
  demo_game(game, demo);
  const Game& g = of(game);
  if (!match.players || !g.serve.game) return;
  const sv::Q3Game& rules = *g.serve.game;
  size_t row = 0;
  for (int n = 0; n < rules.set.max_clients; n++) {
    const sv::Q3Client& c = rules.clients[size_t(n)];
    if (!played(c)) continue;
    if (row >= match.players->size() || row >= r.players.size()) return;
    ge::replay::metadata::MatchPlayer& p = (*match.players)[row++];
    if (!p.stats) p.stats.emplace();
    const auto count = [&](int slot) { return int64_t{c.ps.persistant[slot]}; };
    if (rules.set.game_type >= gc::kQ3GameCaptureTheFlag)
      p.stats->captures = count(gc::kQ3PersCaptures);
    p.stats->awards = {
        {"impressive", count(gc::kQ3PersImpressive)}, {"excellent", count(gc::kQ3PersExcellent)},
        {"gauntlet", count(gc::kQ3PersGauntletFrag)}, {"capture", count(gc::kQ3PersCaptures)},
        {"defend", count(gc::kQ3PersDefend)},         {"assist", count(gc::kQ3PersAssist)}};
  }
}

std::string status(const void* game) {
  const Q3Serve& s = of(game).serve;
  return "frames=" + std::to_string(s.frames) + " snapshots=" + std::to_string(s.snapshots);
}

bool console_line(void* game, const std::string& line) {
  Game& g = of(game);
  if (!g.open) return false;
  if (std::vector<std::string> words; ge::gen3::line_words(line, words), words.size() > 1) {
    if (ge::gen3::same_word(words[0], "vstr")) {  // a setting's text run: its commands, one by one
      run_line(g, line, [&g](std::string_view one) {
        if (g.serve.running) q3_serve_console(g.serve, std::string(one));
      });
      drain(g);
      return true;
    }
  }
  if (run_own(g, line)) {
    drain(g);
    return true;
  }
  if (!g.serve.running) return false;
  // The rules' own words (a say, a ban, a forced team); a line they do not take comes back asked.
  const size_t before = g.serve.asked.size();
  q3_serve_console(g.serve, line);
  bool taken = true;
  if (g.serve.asked.size() > before && g.serve.asked[before] == line) {
    g.serve.asked.erase(g.serve.asked.begin() + std::ptrdiff_t(before));
    taken = false;
  }
  drain(g);
  return taken;
}

void console_lines(void* game, std::vector<std::string>& out) {
  Game& g = of(game);
  for (std::string& line : g.said) out.push_back(std::move(line));
  g.said.clear();
  for (std::string& line : g.pov.files.errors) out.push_back(std::move(line));  // sv_demo_pov
  g.pov.files.errors.clear();
}

std::string drop_error(void* game) {
  Game& g = of(game);
  if (g.serve.fault.empty() || g.serve.fault == g.fault_told) return {};
  g.fault_told = g.serve.fault;
  g.cvars.set("com_errormessage", g.fault_told, con::Source::code);  // the last one, kept
  return g.fault_told;
}

void crash(void* game, const std::string& text) {
  ge::gen3::server_drop_all(of(game).serve.host.end, text);
}

void quit(void* game, const std::string& reason, bool restart) {
  Game& g = of(game);
  if (!g.open) return;
  const std::string told = !reason.empty() ? reason : restart ? "Server restarted" : "Server quit";
  crash(game, told);
  beat(g, g.serve.last_us < 0 ? 0 : g.serve.last_us, true);  // the masters ask, and hear nothing
  q3_host_flush(g.serve.host, g.serve.last_us < 0 ? 0 : g.serve.last_us);
}

void maps(const void* game, std::vector<std::string>& out) {
  const Game& g = of(game);
  out = with_repo_maps(gc::content::map_names(g.files, *g.content), g.repo_index);
}

// The rules a server may set: the game's own, then the map repositories'.
std::span<const gs::GameRule> all_rules() {
  static const std::vector<gs::GameRule> rules = [] {
    std::vector<gs::GameRule> out(std::begin(kRules), std::end(kRules));
    for (const gs::GameRule& r : kMapRepoRules) out.push_back(r);
    return out;
  }();
  return rules;
}

const gs::ServerGame& make() {
  static const gs::ServerGame game = [] {
    gs::ServerGame s;
    s.binary = "sesv";
    s.title = "Shooter's Edge on Quake III Arena's protocol";
    s.version_text = kProgramVersion;
    s.protocol = ge::net::protocol_id("shooters_edge", 1);
    s.default_port = kPortQ3;
    s.max_clients = std::min(int(gc::kQ3MaxClients), gs::kMaxClients);
    s.default_map = kFirstMap;
    s.default_hostname = "noname";  // the game's own name for a server nobody named
    s.base_dir = "baseq3";
    s.scope_names = "q3";
    s.data_folder = shared_data;
    s.shared_game = "q3";
    s.rules = all_rules().data();
    s.rule_count = int(all_rules().size());
    s.names = ge::gen3::kServerSettingNames;
    s.name_count = int(std::size(ge::gen3::kServerSettingNames));
    // Then what the rules and their server bind for themselves (g_speed, timelimit).
    static const std::vector<gs::GameRule> rules = [&s] {
      std::vector<gs::GameRule> all(all_rules().begin(), all_rules().end());
      for (const gs::GameRule& r : rules_own_settings("q3", s)) all.push_back(r);
      return all;
    }();
    s.rules = rules.data();
    s.rule_count = int(rules.size());
    s.create = create;
    s.destroy = destroy;
    s.frame_seconds = frame_seconds;
    s.frame = frame;
    s.seated = seated;
    s.people = people;
    s.joined_bots = joined_bots;
    s.rest = rest;
    // The core's `timescale` and `fixedtime` (cheats): the server's frames at the game's speed.
    s.game_speed = true;
    s.speed = speed;
    s.command_names = ge::gen3::kServerCommandNames;
    s.command_name_count = int(std::size(ge::gen3::kServerCommandNames));
    s.set_seats = set_seats;
    s.hash = hash;
    s.console_lines = console_lines;
    s.console = console_line;
    s.quit = quit;
    s.drop_error = drop_error;
    s.crash = crash;
    s.maps = maps;
    s.status = status;
    s.fill_status = fill_status;
    s.rule_now = rule_now;
    s.configured = configured;
    s.default_timeout_s = 200;
    s.recorded_game = [](const void*) { return std::string(client::kQ3RecordedGame); };
    s.plays_recording_of = [](std::string_view word) { return word == client::kQ3RecordedGame; };
    s.serve = serve;
    s.net_frame = net_frame;
    s.native_node = [](void* g) -> ge::net::Node* {
      const Q3Host& host = of(g).serve.host;
      return host.tunnel ? host.tunnel->node.get() : nullptr;
    };
    s.listing = listing_protocol("q3");
    s.tv_frame = [](const void* state, std::vector<uint8_t>& out) {
      const Game& g = of(state);
      q3_serve_tv_frame(*g.tv, *g.serve_ptr, out);
    };
    s.tv_keyframe = [](const void* state, std::vector<uint8_t>& out) {
      const Game& g = of(state);
      q3_serve_tv_keyframe(*g.tv, *g.serve_ptr, out);
    };
    s.player_view = [](const void* state, int player, std::vector<uint8_t>& out) {
      q3_serve_player_view(of(state).serve, player, out);
    };
    // The players' commands the last frame handed the rules (the clients', then the server's own
    // bots'), for the recording's commands track.
    s.tv_commands = [](const void* state, std::vector<ge::replay::PlayerCommand>& out) {
      const Game& g = of(state);
      out.insert(out.end(), g.serve.commands.begin(), g.serve.commands.end());
      out.insert(out.end(), g.bots.commands.begin(), g.bots.commands.end());
    };
    // The weapons a command names (`PlayerCommand::weapon`, `fired`), numbered as the game's own.
    s.command_weapons = kQ3CommandWeapons;
    s.command_buttons = kQ3CommandButtons;
    s.command_move = "a 127th of full speed: forward, right, up (up jumps, down crouches)";
    s.phase = phase;
    s.match_report = match_report;
    s.demo_match = demo_match;
    s.demo_game = demo_game;
    s.plain_name = &shooters_edge::client::q3_plain_name;
    s.recorded = [](void*, const gs::ServerConfig& c, const std::string& path) {
      return shooters_edge::client::hot_recorded(c, "baseq3", path);  // sv_hotspots
    };
    s.demo_pov = [](void* g, bool on, const std::string& folder, std::string&) {
      Q3PovRecorder& r = of(g).pov;  // sv_demo_pov, the core's
      if (!on) q3_pov_end_all(r);
      r.on = on;
      r.files.dir = folder;
      return true;
    };
    s.recording_done = [](void* g, std::string& path) {  // every player's own, packed
      return q3_pov_take(of(g).pov, path);
    };
    q3_watch_hooks(s);
    return s;
  }();
  return game;
}

}  // namespace detail::q3_dedicated

// The masters the community's server lists read (UDP 27950), as the players' browsers ask them.
const char* const kQ3CommunityMasters[3] = {"master.quake3arena.com", "master.ioquake3.org",
                                            "dpmaster.deathmask.net"};

void q3_ship_masters(bool on) { ship_masters = on; }

const gs::ServerGame& q3_dedicated_game() { return make(); }

Q3Serve& q3_dedicated_serve(void* game) { return of(game).serve; }

namespace {

constexpr int32_t kSentAheadMs = 200;  // the furthest ahead of the level's clock a command counts

// The player playing in `slot`, alive or dead, or null.
server::Q3Ent* playing_in(server::Q3Game& g, int slot) {
  if (slot < 0 || slot >= g.set.max_clients) return nullptr;
  const server::Q3Client* const c = server::q3_player(g, slot);
  return c != nullptr && c->pers.connected == server::Q3Connected::yes &&
                 (c->ps.move_type == ge::classic::kQ3MoveNormal ||
                  c->ps.move_type == ge::classic::kQ3MoveDead)
             ? &g.ents[slot]
             : nullptr;
}

}  // namespace

bool q3_served_player(void* game, int slot, server::PlayerPlace& out) {
  namespace gc = ge::classic;
  server::Q3Game& g = *of(game).serve.game;
  const server::Q3Ent* const e = playing_in(g, slot);
  if (e == nullptr) return false;
  const gc::Q3PlayerState& ps = g.client_of(*e).ps;
  out.origin = gc::q3_vec(ps.origin);
  out.view = gc::q3_vec(ps.view_angles);
  out.velocity = gc::q3_vec(ps.velocity);
  out.eye = static_cast<float>(ps.view_height);
  out.health = static_cast<float>(ps.stats[gc::kQ3StatHealth]);
  out.on_ground = ps.ground_entity != gc::kQ3EntityNone;
  out.dead = ps.move_type == gc::kQ3MoveDead;
  out.liquid = e->water_level <= 0                   ? 0
               : (e->water_type & gc::kQ3Lava) != 0  ? ge::shooter::kContentsLava
               : (e->water_type & gc::kQ3Slime) != 0 ? ge::shooter::kContentsSlime
                                                     : ge::shooter::kContentsWater;
  return true;
}

bool q3_serve_player_at(void* game, int slot, const server::PlayerPlace& at, int32_t sent_to) {
  server::Q3Game& g = *of(game).serve.game;
  server::Q3Ent* const e = playing_in(g, slot);
  if (e == nullptr || g.client_of(*e).ps.move_type == ge::classic::kQ3MoveDead ||
      !server::q3_stand_player(g, *e, at.origin, at.view, at.velocity))
    return false;
  // What he sent before he stood here is still to come: it was made for where he was.
  int32_t& ran_to = g.client_of(*e).ps.command_time;
  ran_to = std::max(ran_to, std::min(sent_to, g.level.time + kSentAheadMs));
  return true;
}

}  // namespace shooters_edge::net
