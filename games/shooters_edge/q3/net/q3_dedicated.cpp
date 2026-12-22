// Quake III Arena's dedicated server (q3_dedicated.hpp): the served match as the server core's
// game: its frame, the console's lines, the status and the match report.
//
// ge:summary Quake III Arena's dedicated server: the served match as the server core's game
// ge:keywords q3 dedicated server-game settings status sv_lanforcerate vminfo vmprofile
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include "shooters_edge/q3/net/q3_dedicated.hpp"

#include "shooters_edge/q3/net/q3_dedicated_internal.hpp"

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

int seats_taken(const Game& g) {
  int n = 0;
  for (const Q3ServerSlot& slot : g.serve.host.end.slots)
    n += slot.state >= Q3SlotState::connected ? 1 : 0;
  return n;
}

// The masters named now, resolved when the names moved; then a heartbeat to each when one is due.
void beat(Game& g, int64_t now_us, bool force) {
  if (g.serve.host.socket == &g.idle) return;  // offline: no master is so much as looked up
  std::string named;
  for (const std::string& m : g.masters) named += m + "\n";
  if (named != g.masters_read) {
    g.masters_read = named;
    g.beats.masters.clear();
    g.master_names.clear();
    g.beats.next_ms = 0;
    for (const std::string& m : g.masters) {
      if (m.empty()) continue;
      ge::net::Address to;
      std::string why;
      g.said.push_back("Looking up the master " + m + ".");
      if (ge::net::parse_address(m, to) || ge::net::resolve_ipv4(m, kQ3MasterPort, to, &why)) {
        g.beats.masters.push_back(to);
        g.master_names.push_back(m);
        g.said.push_back("The master " + m + " is at " + ge::net::to_string(to) + ".");
      } else {
        g.said.push_back("The master " + m + " was not found.");
      }
    }
  }
  if (!g.listed) return;
  const std::string text = ge::gen3::heartbeat_text(kQ3HeartbeatWord);
  const std::vector<uint8_t> packet = ge::gen3::oob_text(text);
  for (const ge::net::Address& to : ge::gen3::beats_due(g.beats, now_us / 1000, seats_taken(g),
                                                        g.config.host.server.max_clients, force)) {
    for (size_t i = 0; i < g.beats.masters.size(); i++)
      if (g.beats.masters[i] == to)
        g.said.push_back("Telling the master " + g.master_names[i] + " this server is up.");
    ge::net::transport_send(*g.serve.host.socket, to, packet.data(), packet.size(), now_us);
  }
}

// The server end's lines for this console; then the remote console's lines that passed the
// password: each run as the server's console runs one, what it printed sent back to its sender.
void run_rcons(Game& g) {
  Q3ServerEnd& end = g.serve.host.end;
  for (std::string& note : std::exchange(end.rcon_notes, {})) g.said.push_back(std::move(note));
  for (std::string& note : std::exchange(end.notes, {})) g.said.push_back(std::move(note));
  for (const Q3RconAsk& ask : std::exchange(end.rcon_asked, {})) {
    const size_t before = g.said.size();
    std::vector<std::string> words;
    ge::gen3::line_words(ask.line, words);
    if (!words.empty() && !console_line(&g, ask.line) && g.said.size() == before)
      g.said.push_back("Unknown command \"" + words[0] + "\"");
    std::string answer;
    for (size_t i = before; i < g.said.size(); i++) answer += g.said[i] + "\n";
    q3_server_rcon_answer(end, ask.from, answer);
  }
}

// THE MATCH LOG ON DISK: whatever the rules logged since the last pass is added to the file's
// end, so a file kept across matches holds them one after another. A file that cannot be opened
// is said once and asked for again only under another name.
void keep_log(Game& g) {
  MatchLog& log = g.log;
  const sv::Q3Game& game = *g.serve.game;
  if (log.of != &game || game.log.size() < log.at) {
    log.of = &game;
    log.at = 0;
  }
  const std::string path = log.name.empty() ? std::string() : log.folder + "/" + log.name;
  if (path != log.open) {
    if (log.file.is_open()) log.file.close();
    log.file.clear();
    log.open = path;
    if (!path.empty()) {
      log.file.open(path, std::ios::app | std::ios::binary);
      if (!log.file) g.said.push_back("The match log " + path + " could not be opened.");
    }
  }
  const std::string_view fresh = std::string_view(game.log).substr(log.at);
  log.at = game.log.size();
  if (fresh.empty() || !log.file.is_open()) return;
  log.file.write(fresh.data(), std::streamsize(fresh.size()));
  if (log.sync) log.file.flush();
}

void pass(Game& g, int64_t now_us) {
  g.now_s = double(now_us) / 1e6;
  Q3ServerConfig& told = g.serve.host.end.config;  // the settings the end reads as they stand
  told.max_rate = g.max_rate;
  told.lan_force_rate = g.lan_unpaced;
  told.min_ping = g.min_ping;
  told.max_ping = g.max_ping;
  // Standing under a window's menu, nobody's silence counts against them (q3_serve.hpp).
  told.timeout_ms = g.serve.paused ? std::numeric_limits<int32_t>::max() : g.timeout_s * 1000;
  told.zombie_ms = g.zombie_s * 1000;
  told.reconnect_ms = g.reconnect_s * 1000;
  told.flood_protect = g.flood_protect;
  told.private_clients = std::min(g.reserved, told.max_clients);
  told.private_password = g.reserved_password;
  told.show_packets = g.show_packets;
  told.show_drop = g.show_drop;
  told.single_player_active = g.single_player;
  g.serve.config.keywords = g.keywords;
  g.serve.host.end.game_folder = g.mod;
  g.serve.host.end.config.pad_packets = g.pad_packets;
  // The level clock is 32 bits of milliseconds: well before it runs out everyone is let go and
  // the next map starts it from nothing.
  if (g.serve.running && g.serve.time > kClockEndMs) {
    empty_server(g, "Restarting server due to time wrapping");
    g.serve.time = 0;
    next_map(g);
  }
  if (g.kill) {
    empty_server(g, "Server was killed.");
    g.cvars.set("sv_killserver", "0", con::Source::local);
  }
  // Resting or standing under a window's menu, no brain runs either.
  const bool bots_think = g.own_bots && !g.serve.resting && !g.serve.paused;
  g.bots.commands.clear();
  // `sv_physics` changed during a map: the players move by it from this frame, their windows told.
  if (g.serve.running && g.level && !g.serve.game->module &&
      sv::q3_read_feel(g.cvars, g.serve.game->set)) {
    g.level->tracer->set_rules(sv::q3_trace_rules(g.serve.game->set));
    q3_serve_settings_told(g.serve);
  }
  if (bots_think) q3_serve_bots_before(g.bots, g.serve, now_us);
  q3_serve_frame(g.serve, now_us);
  repo_step(g);
  step_map_repo_index(g.repo_index, g.repo, g.now_s);
  if (bots_think) {
    q3_serve_bots_after(g.bots, g.serve);
    for (std::string& line : std::exchange(g.bots.said, {})) g.said.push_back(std::move(line));
  }
  if (std::exchange(g.map_start_due, false) && g.serve.running && !g.map_start.empty()) {
    const std::string lines = g.map_start;  // a line of it may set it anew
    run_line(g, lines, [&g](std::string_view one) { q3_serve_console(g.serve, std::string(one)); });
  }
  if (g.serve.game) sv::q3_settle_settings(g.cvars, g.serve.game->set);
  if (g.serve.paused != (g.cvars.find("sv_paused")->integer() != 0))
    g.cvars.set("sv_paused", g.serve.paused ? "1" : "0", con::Source::code);
  keep_log(g);
  drain(g);
  run_rcons(g);
  for (std::string& line : std::exchange(g.serve.host.end.channel_notes, {}))
    g.said.push_back(std::move(line));
  beat(g, now_us, std::exchange(g.beat_asked, false));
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
  return seats_taken(g) + std::popcount(g.serve.host.end.bots);
}

// The people: every connected client is one (a bot holds no client's slot).
int people(const void* game) { return seats_taken(of(game)); }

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
std::string variant(const void*) { return "q3"; }

// The core's settings moved while the server runs: the ones the match reads of them, in force at
// once and told to the clients. The rules' own came line by line (console_line).
bool configured(void* game, const gs::ServerConfig& c, std::string&) {
  Game& g = of(game);
  if (c.password != g.told.password) g.cvars.set("g_password", c.password, con::Source::local);
  g.serve.host.end.config.rcon_password = c.rcon_password;
  if (c.cheats != g.told.cheats) g.serve.game->set.cheats = c.cheats != 0;
  g.serve.config.host_name = c.hostname;
  g.timeout_s = static_cast<int32_t>(c.timeout_s);
  for (std::string& line : settings_for_the_next_start(g.told, c))
    g.said.push_back(std::move(line));
  g.told = c;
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
  st.mode = mode_of(s.game->set.game_type);
  st.max_players = g.config.host.server.max_clients;
  st.locked = !s.game->set.password.empty();
  if (!s.running) return;
  const Q3ServerEnd& end = s.host.end;
  for (size_t n = 0; n < end.slots.size() && int(n) < s.game->set.max_clients; n++) {
    const sv::Q3Client& c = s.game->clients[n];
    if (end.slots[n].state < Q3SlotState::connected || c.pers.connected == sv::Q3Connected::no)
      continue;
    ge::net::StatusPlayer p;
    p.name = c.pers.name;
    p.score = c.ps.persistant[gc::kQ3PersScore];
    p.ping_ms = uint16_t(std::clamp(c.ps.ping, 0, 999));
    st.players.push_back(std::move(p));
  }
}

// Warm-up until the rules start the match, the scores once they end it: what the core's features
// act on (sv_autorecord keeps each match from its first frame to its last).
gs::LobbyPhase phase(const void* game) { return q3_serve_phase(of(game).serve); }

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
    if (c.pers.connected != sv::Q3Connected::yes || c.sess.team == gc::kQ3TeamSpectator) continue;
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

std::string status(const void* game) {
  const Q3Serve& s = of(game).serve;
  return "frames=" + std::to_string(s.frames) + " snapshots=" + std::to_string(s.snapshots);
}

// `status`: the map and every client held, a line each: its slot, score, ping (CNCT while it
// loads, ZMBI once dropped), name, the time since it last sent, its address, qport and rate.
void say_status(Game& g) {
  const Q3Serve& s = g.serve;
  g.said.push_back("map: " + g.level->name);
  g.said.push_back("num score ping name            lastmsg address               qport rate");
  g.said.push_back("--- ----- ---- --------------- ------- --------------------- ----- -----");
  const Q3ServerEnd& end = s.host.end;
  const auto cell = [](std::string& row, const std::string& text, size_t width, bool right) {
    const size_t pad = width > text.size() ? width - text.size() : 0;
    row += right ? std::string(pad, ' ') + text : text + std::string(pad, ' ');
    row += ' ';
  };
  for (size_t n = 0; n < end.slots.size() && int(n) < s.game->set.max_clients; n++) {
    const Q3ServerSlot& slot = end.slots[n];
    if (slot.state == Q3SlotState::free) continue;
    const sv::Q3Client& c = s.game->clients[n];
    std::string row;
    cell(row, std::to_string(n), 3, true);
    cell(row, std::to_string(c.ps.persistant[gc::kQ3PersScore]), 5, true);
    cell(row,
         slot.state == Q3SlotState::zombie  ? "ZMBI"
         : slot.state < Q3SlotState::active ? "CNCT"
                                            : std::to_string(std::min(c.ps.ping, 9999)),
         4, true);
    cell(row, slot.name, 15, false);
    cell(row, std::to_string(std::max(0, end.now_ms - slot.last_packet_ms)), 7, true);
    cell(row, ge::net::to_string(slot.address), 21, false);
    cell(row, std::to_string(slot.channel.qport), 5, true);
    cell(row, std::to_string(slot.rate), 5, true);
    row.pop_back();
    g.said.push_back(std::move(row));
  }
  for (int n = 0; n < 64; n++) {
    if (!bot_in(g, n)) continue;  // a bot of the server's own or the mod's: no address
    std::string row;
    cell(row, std::to_string(n), 3, true);
    cell(row, std::to_string(s.game->clients[n].ps.persistant[gc::kQ3PersScore]), 5, true);
    cell(row, "0", 4, true);
    cell(row, ge::gen3::info_get(s.game->user_info[n], "name"), 15, false);
    cell(row, "0", 7, true);
    cell(row, "bot", 21, false);
    cell(row, "0", 5, true);
    cell(row, "0", 5, true);
    row.pop_back();
    g.said.push_back(std::move(row));
  }
}

bool console_line(void* game, const std::string& line) {
  Game& g = of(game);
  if (!g.open) return false;
  if (std::vector<std::string> words; ge::gen3::line_words(line, words), !words.empty()) {
    if (ge::gen3::same_word(words[0], "status")) {
      say_status(g);
      return true;
    }
  }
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
  Game& g = of(game);
  Q3ServerEnd& end = g.serve.host.end;
  for (size_t n = 0; n < end.slots.size(); n++)
    if (end.slots[n].state >= Q3SlotState::connected) q3_server_drop(end, int(n), text);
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
    s.rules = all_rules().data();
    s.rule_count = int(all_rules().size());
    static constexpr gs::SettingName kNames[] = {{"rconpassword", "rcon_password"}};
    s.names = kNames;
    s.name_count = int(std::size(kNames));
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
    s.rest = rest;
    // The core's `timescale` and `fixedtime` (cheats): the server's frames at the game's speed.
    s.game_speed = true;
    s.speed = speed;
    // The game's spelling of the core's `resetall`.
    static constexpr gs::CommandName kCommands[] = {{"cvar_restart", "resetall"}};
    s.command_names = kCommands;
    s.command_name_count = int(std::size(kCommands));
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
    s.variant = variant;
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
    s.command_weapons =
        "gauntlet machinegun shotgun grenade_launcher rocket_launcher lightning railgun plasma "
        "bfg grappling_hook";
    s.command_buttons =
        "attack talk use_holdable gesture walking affirmative negative get_flag guard_base "
        "patrol follow_me any";
    s.command_move = "a 127th of full speed: forward, right, up (up jumps, down crouches)";
    s.phase = phase;
    s.match_report = match_report;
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

}  // namespace shooters_edge::net
