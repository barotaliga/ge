// engine/server: the server core. The sample game served dedicated, listen and over the simulated
// network gives one digest; a LAN browser sees the server by its name with its seats rising as
// players join; every player is seated; the networked run replays to the bit under a bad network.
// The settings: server.cfg, then the flags, then +commands, a cfg's mistake named at its line, a
// flag unknown or out of range refused. Shooter's Edge's ServerGame runs its host frame for frame
// as the host driven by hand.
//
// ge:summary Test: the server core: one digest three ways, the LAN browser, settings, a real game
// ge:keywords test server dedicated-server listen-server server-cfg flags lan-browser digest
// ge:skill net testing
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "loop/game_speed.hpp"
#include "net/sim_network.hpp"
#include "replay/series.hpp"
#include "server/autorecord.hpp"
#include "server/listen_console.hpp"
#include "server/main.hpp"
#include "server/record.hpp"
#include "server/sample.hpp"
#include "server/trial.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/server/dedicated.hpp"
#include "shooters_edge/server/host.hpp"
#include "shooters_edge/server/stand_in.hpp"

using namespace ge::server;

namespace {

TrialConfig sample_trial() {
  TrialConfig t;
  t.server.hostname = "Ring Night";
  t.server.bots = 4;
  t.server.maxclients = 8;
  t.server.seconds = 8;
  t.clients = 3;
  return t;
}

const ServerTrial& lan_trial() {
  static const ServerTrial t = run_server_trial(sample_trial());
  return t;
}

// A console whose only file is the base game's `server.cfg` with `text`.
void cfg_files(ge::console::Console& con, const std::string& text) {
  con.set_files(
      // A callback held in a std::function: what it throws (a string out of memory)
      // reaches its caller, as any call's does.
      // NOLINTNEXTLINE(bugprone-exception-escape)
      [text](std::string_view name, std::string& out) {
        if (name != "base/server.cfg") return false;
        out = text;
        return true;
      },
      [](std::string_view, std::string_view) { return false; });
}

}  // namespace

TEST(server_one_digest_dedicated_listen_and_networked) {
  const ServerTrial& t = lan_trial();
  CHECK(t.error.empty());
  CHECK(t.ok);
  CHECK(t.frames == 480);
  CHECK(t.dedicated == t.listen && t.listen == t.networked);
  CHECK(t.listen_client_frames == 1152);  // 8 s at 144 Hz
}

TEST(server_lan_browser_sees_it_by_name_with_its_seats) {
  const ServerTrial& t = lan_trial();
  CHECK(t.sightings.size() >= 6);
  CHECK(t.lan_answers >= 6);
  for (const TrialSighting& s : t.sightings) {
    CHECK(s.name == "Ring Night");
    CHECK(s.max_players == 8);
    CHECK(!s.locked);
  }
  // The four bots from the start, then a player a second.
  CHECK(t.sightings.front().seated == 4);
  CHECK(t.sightings.back().seated == 7);
  for (size_t i = 1; i < t.sightings.size(); i++)
    CHECK(t.sightings[i].seated >= t.sightings[i - 1].seated);
}

TEST(server_every_player_is_seated) {
  const ServerTrial& t = lan_trial();
  CHECK(t.clients_seated == 3);
  CHECK(t.seated_at_s.size() == 3);
  for (double s : t.seated_at_s) CHECK(s >= 0 && s < 0.5);
  CHECK(t.status.find("seated=4 clients=3") != std::string::npos);
  CHECK(t.banner.find("\"Ring Night\"") != std::string::npos);
}

TEST(server_networked_run_replays_under_a_bad_network) {
  TrialConfig c = sample_trial();
  c.server.password = "secret";
  CHECK(ge::net::conditions_preset("bad", c.link));
  const ServerTrial a = run_server_trial(c);
  const ServerTrial b = run_server_trial(c);
  CHECK(a.ok);
  CHECK(a.digest == b.digest);
  CHECK(a.sightings.size() == b.sightings.size());
  CHECK(!a.sightings.empty() && a.sightings[0].locked);
  CHECK(a.digest != lan_trial().digest);
}

TEST(server_settings_cfg_then_flags_then_commands) {
  ge::console::Console con(true);
  cfg_files(con, "sv_hostname \"From the cfg\"\nsv_maxclients 12\nsv_description \"cfg\"\n");
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK(server_configure(con,
                         {"--name=From the flag", "--port=27999", "--for=3", "+set",
                          "sv_description", "from a command"},
                         c, cfg, sample_game(), error));
  CHECK(error.empty());
  CHECK(c.hostname == "From the flag");  // the flag over the cfg
  CHECK(c.maxclients == 12);             // the cfg over the fallback
  CHECK(c.description == "from a command");
  CHECK(c.port == 27999);
  CHECK(c.map == "ring");                // the game's default
  CHECK(c.seconds == 3 && !c.realtime);  // a timed run goes as fast as it can
}

// Started with no run of its own asked for, it is a server people play on: paced, until stopped.
TEST(a_plain_start_serves_on_the_wall_clock_until_stopped) {
  ge::console::Console con(true);
  cfg_files(con, "");
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK(server_configure(con, {"--port=27999"}, c, cfg, sample_game(), error));
  CHECK(c.seconds == 0 && c.realtime);
  ServerConfig off;
  CHECK(server_configure(con, {"--offline"}, off, cfg, sample_game(), error));
  CHECK(off.seconds == 60 && !off.realtime);
}

// The first command needs no `+`, even after flags that become `+set` lines of their own.
TEST(server_first_command_needs_no_plus) {
  ge::console::Console con(true);
  cfg_files(con, "");
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK(server_configure(con, {"--port=27999", "set", "sv_description", "bare"}, c, cfg,
                         sample_game(), error));
  CHECK(error.empty());
  CHECK(c.description == "bare");
  CHECK(c.port == 27999);
}

TEST(server_settings_refused_with_where_and_next) {
  {
    ge::console::Console con(true);
    cfg_files(con, "sv_hostname ok\nnot_a_command 1\n");
    ServerConfig c;
    ServerCfg cfg;
    std::string error;
    CHECK(!server_configure(con, {}, c, cfg, sample_game(), error));
    CHECK(error.find("base/server.cfg:2") != std::string::npos);
  }
  {
    ge::console::Console con(true);
    cfg_files(con, "");
    ServerConfig c;
    ServerCfg cfg;
    std::string error;
    CHECK(!server_configure(con, {"--colour=red"}, c, cfg, sample_game(), error));
    CHECK(error.find("unknown flag '--colour=red'") != std::string::npos);
    CHECK(error.find("--help") != std::string::npos);
  }
  {
    ServerConfig c;
    c.map = "ring";
    c.bots = 9;
    c.maxclients = 8;
    Server s;
    std::string error;
    CHECK(!server_open(s, sample_game(), c, nullptr, nullptr, error));
    CHECK(error.find("raise sv_maxclients") != std::string::npos);
  }
}

TEST(server_help_names_every_flag) {
  const std::string help = server_help(sample_game());
  for (const char* f :
       {"--name", "--description", "--ip", "--port", "--maxclients", "--map", "--for", "--realtime",
        "--offline", "--replay", "--root", "--base", "--mod", "--cfg", "--explain"})
    CHECK(help.find(f) != std::string::npos);
  // A player's bots join as clients from the game's bot program: the server takes no count.
  CHECK(help.find("--bots") == std::string::npos);
}

// Shooter's Edge through the core is its host, frame for frame.
TEST(server_shooters_edge_runs_its_host_frame_for_frame) {
  namespace se = shooters_edge::server;
  ServerConfig c;
  c.map = "arena";
  c.bots = 4;
  c.maxclients = 8;
  c.seed = 3;
  Server s;
  std::string error;
  CHECK(server_open(s, se::dedicated_game(), c, nullptr, nullptr, error));
  CHECK(error.empty());

  se::Host h;
  se::HostSettings hs;
  hs.maxclients = 8;
  hs.max_edicts = 64 + 16 * 8;
  hs.seed = 3;
  hs.map = "arena";
  hs.record = false;
  CHECK(se::host_create(h, hs, error));
  std::vector<se::StandIn> stand_ins(4);
  for (int b = 0; b < 4; b++) {
    stand_ins[static_cast<size_t>(b)] = se::make_stand_in(3, b);
    se::host_add_bot(h, se::stand_in_source(stand_ins[static_cast<size_t>(b)]));
  }
  for (int n = 0; n < 300; n++) {
    server_frame(s);
    se::host_frame(h, nullptr, 0);
    if (server_digest(s) != ge::shooter::server_hash(h.sv)) {
      CHECK(false);
      break;
    }
  }
  CHECK(server_status(s).find("seated=4") != std::string::npos);
}

namespace {
std::string g_map = "ring";
void map_status(const void*, ge::net::Status& st) { st.map = g_map; }
}  // namespace

// The port is one setting under both names: a dedicated server's net_port and a hosting window's
// sv_port, so one cfg line serves both.
// A game's own name for a server nobody named, and a name given kept over it.
TEST(a_game_names_a_server_nobody_named) {
  ServerGame game = sample_game();
  game.default_hostname = "Arena";
  ServerConfig c;
  ge::console::Cvars cv(true);
  add_server_cvars(cv, c, game);
  CHECK(c.hostname == "Arena" && cv.find("sv_hostname")->value == "Arena");
  ServerConfig named;
  named.hostname = "Friday duels";
  ge::console::Cvars cv2(true);
  add_server_cvars(cv2, named, game);
  CHECK(named.hostname == "Friday duels");
  ServerConfig plain;
  ge::console::Cvars cv3(true);
  add_server_cvars(cv3, plain, sample_game());
  CHECK(plain.hostname == "server");
}

TEST(the_port_answers_to_both_names) {
  ServerConfig c;
  ge::console::Cvars dedicated(true);
  add_server_cvars(dedicated, c, sample_game());
  CHECK(dedicated.find("sv_port") != nullptr &&
        dedicated.find("sv_port") == dedicated.find("net_port"));
  ge::console::Cvars window(true);
  bool lobby = false;
  LobbySettings lobby_settings;
  int port = 0, maxclients = 0;
  LoginSettings login;
  std::string hostname = "host", password, gateway, masters, rendezvous, visibility;
  int open_port = 0;
  add_listen_cvars(window, {lobby, lobby_settings, port, maxclients, login, hostname, password,
                            open_port, gateway, masters, rendezvous, visibility});
  window.set("net_port", "27511", ge::console::Source::local);
  CHECK(port == 27511 && window.find("net_port") == window.find("sv_port"));
  // The password is the dedicated server's name too, so a cfg line serves both.
  for (const char* name : {"sv_password", "sv_hostname", "sv_open_port", "sv_gateway", "sv_master",
                           "sv_rendezvous", "sv_visibility"})
    CHECK_MSG(window.find(name) != nullptr && dedicated.find(name) != nullptr, name);
  // Bots are not a hosting setting: they join as clients (ServerConfig::bots is set in code).
  CHECK(window.find("sv_bots") == nullptr && dedicated.find("sv_bots") == nullptr);
  window.set("sv_password", "moon", ge::console::Source::local);
  window.set("sv_open_port", "1", ge::console::Source::local);
  window.set("sv_gateway", "192.168.1.1", ge::console::Source::local);
  CHECK(password == "moon" && open_port == 1 && gateway == "192.168.1.1");
}

// sv_mapcmd runs once after each map loads: the first map, then each the game's status names anew.
TEST(sv_mapcmd_is_due_once_after_each_map_loads) {
  ServerGame game = sample_game();
  game.fill_status = map_status;
  ServerConfig c;
  ge::console::Console con;
  add_server_cvars(con.cvars(), c, game);
  con.execute("sv_mapcmd \"say hello\"\n");
  CHECK(c.mapcmd == "say hello");
  c.map = "ring";
  c.offline = true;
  Server s;
  std::string error, seen;
  CHECK_MSG(server_open(s, game, c, nullptr, nullptr, error), error);
  g_map = "ring";
  int due = 0;
  for (int n = 0; n < 30; n++) {
    if (n == 10) g_map = "dm2";
    if (n == 20) g_map = "ring";
    server_frame(s);
    if (server_map_loaded(s, seen)) due++;
  }
  CHECK(due == 3);
  CHECK(seen == "ring");
  g_map = "";  // a game between maps names none: nothing is due
  CHECK(!server_map_loaded(s, seen));
}

// sv_maxclients set while a map runs waits for the next map, then becomes the seats: the game's
// own too. A count the game refuses keeps the seats and keeps waiting.
int g_game_seats = 0;
bool game_seats(void*, int seats, std::string& error) {
  if (seats > 6) {
    error = "the game holds 6 at most";
    return false;
  }
  g_game_seats = seats;
  return true;
}

TEST(sv_maxclients_becomes_the_seats_at_the_next_map) {
  ServerGame game = sample_game();
  game.fill_status = map_status;
  game.set_seats = game_seats;
  ServerConfig c;
  ge::console::Console con;
  add_server_cvars(con.cvars(), c, game);
  c.map = "ring";
  c.offline = true;
  Server s;
  std::string error, seen;
  CHECK_MSG(server_open(s, game, c, nullptr, nullptr, error), error);
  g_map = "ring";
  server_frame(s);
  CHECK(server_map_loaded(s, seen) && server_seats_at_map(s, con.cvars()).empty());
  const int was = s.config.maxclients;
  con.cvars().set("sv_maxclients", "4", ge::console::Source::local);  // waits for the next map
  CHECK(s.config.maxclients == was && con.cvars().find("sv_maxclients")->has_latched);
  g_map = "dm2";
  server_frame(s);
  CHECK(server_map_loaded(s, seen));
  CHECK(server_seats_at_map(s, con.cvars()) == "Seats: 4.");
  CHECK(s.config.maxclients == 4 && g_game_seats == 4);
  CHECK(con.cvars().find("sv_maxclients")->value == "4" && c.maxclients == 4);
  con.cvars().set("sv_maxclients", "8", ge::console::Source::local);
  const std::string kept = server_seats_at_map(s, con.cvars());
  CHECK_MSG(kept == "Seats stay at 4: the game holds 6 at most.", kept);
  CHECK(s.config.maxclients == 4 && con.cvars().find("sv_maxclients")->has_latched);
  g_map = "ring";
}

// A recording's header `map` ("" when it has none).
std::string recorded_map(const ge::server::Recording& rec) {
  for (const auto& [k, v] : ge::replay::ged_meta(rec.bytes))
    if (k == "map") return v;
  return "";
}

// A match recorded after the game changed map is named by, and says in its header, the map it was
// played on, not the map the server started on.
TEST(a_recording_after_a_map_change_carries_the_new_map) {
  ServerGame game = sample_game();
  game.fill_status = map_status;
  ServerConfig c;
  c.map = "ring";
  c.bots = 2;
  c.offline = true;
  Server s;
  std::string error;
  CHECK_MSG(server_open(s, game, c, nullptr, nullptr, error), error);
  g_map = "ring";
  Recording first;
  CHECK_MSG(record_begin(first, s, error), error);
  for (int n = 0; n < 10; n++) {
    server_frame(s);
    record_frame(first, s);
  }
  record_finish(first, s);
  CHECK(server_map(s) == "ring" && recorded_map(first) == "ring");
  g_map = "dm2";  // the game moves on
  server_frame(s);
  Recording second;
  CHECK_MSG(record_begin(second, s, error), error);
  server_frame(s);
  record_frame(second, s);
  record_finish(second, s);
  CHECK(s.config.map == "ring");  // the setting still names the first map
  CHECK(server_map(s) == "dm2" && recorded_map(second) == "dm2");
  CHECK(match_record_name(server_map(s), 1794732612) == "dm2-20261115-085012.ged");
  g_map = "";  // a game between maps names none: the configured map stands in
  CHECK(server_map(s) == "ring");
  g_map = "ring";
  server_close(s);
}

// The public status's `goal` key ("" when the sample game's rule is unset).
std::string goal_of(const ServerGame& game, const Server& s) {
  ge::net::Status st;
  game.fill_status(s.state, st);
  for (const auto& k : st.keys)
    if (k.first == "goal") return k.second;
  return "";
}

// A setting `set` made before the game is up is the game's at create; a console line that moves
// it afterwards (its name alone, `set`, a second created setting) reaches the game too, each once.
TEST(a_created_setting_changed_on_the_console_reaches_the_running_game) {
  const ServerGame& game = sample_game();
  ge::console::Console con(true);
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con, {"--offline", "+set", "goal", "30"}, c, cfg, game, error), error);
  CHECK(sync_created(con, c, game, nullptr) == 0);  // no game: kept for create, nobody told
  CHECK(c.created.count("goal") == 1 && c.created["goal"] == "30");
  Server s;
  CHECK_MSG(server_open(s, game, c, nullptr, nullptr, error), error);
  CHECK(goal_of(game, s) == "30");
  const uint64_t sets = cfg.sets;
  con.execute("goal 50\n");  // the console knows the name: the line is not unknown
  CHECK(cfg.sets > sets);    // what the dedicated server's loop waits on
  CHECK(goal_of(game, s) == "30");
  CHECK(sync_created(con, c, game, s.state) == 1);
  CHECK(goal_of(game, s) == "50");
  CHECK(c.created["goal"] == "50");
  CHECK(sync_created(con, c, game, s.state) == 0);  // told once
  con.execute("set goal 70; set colour red\n");
  CHECK(sync_created(con, c, game, s.state) == 1);  // `colour` is not the game's: offered, left
  CHECK(goal_of(game, s) == "70");
  CHECK(c.created["colour"] == "red");
  con.execute("set goal \"7 7\"\n");  // a value the game refuses stays the console's alone
  CHECK(sync_created(con, c, game, s.state) == 0);
  CHECK(goal_of(game, s) == "70");
  server_close(s);
}

// A rule the game declares is read at create; one moved on the running server is told once, and one
// put back to empty (the game's own default) is not sent as a line that would set it to nothing.
TEST(a_declared_rule_changed_on_the_console_reaches_the_running_game) {
  ServerGame game = sample_game();
  const GameRule rules[] = {{"goal", "The cell the players run to."}};
  game.rules = rules;
  game.rule_count = 1;
  ge::console::Console con(true);
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con, {"--offline", "+set", "goal", "30"}, c, cfg, game, error), error);
  CHECK(sync_created(con, c, game, nullptr) == 0);
  CHECK(c.rules["goal"] == "30" && c.created.count("goal") == 0);
  Server s;
  CHECK_MSG(server_open(s, game, c, nullptr, nullptr, error), error);
  CHECK(sync_created(con, c, game, s.state) == 0);  // what create took is not told again
  con.execute("goal 50\n");
  CHECK(sync_created(con, c, game, s.state) == 1);
  CHECK(goal_of(game, s) == "50");
  CHECK(sync_created(con, c, game, s.state) == 0);
  con.execute("goal \"\"\n");
  CHECK(sync_created(con, c, game, s.state) == 0);
  CHECK(goal_of(game, s) == "50");

  // The rule's name typed alone says what the match plays by, where the console's is another.
  const auto answer = [&] {
    std::string said;
    con.set_sink([&](std::string_view line) { said += std::string(line) + "\n"; });
    con.execute("goal\n");
    return said;
  };
  con.set_answer_note([&](const ge::console::Cvar& v) { return rule_note(game, s.state, v); });
  CHECK(answer().find("The match plays") == std::string::npos);  // the game offers no rule_now
  game.rule_now = [](const void*, const char* name) {
    return std::string(std::string_view(name) == "goal" ? "50" : "");
  };
  CHECK_MSG(answer().find("\"goal\" is \"\" (default)\nThe match plays with 50.\n") == 0, answer());
  const ge::console::Cvar& goal = *con.cvars().find("goal");
  CHECK(rule_note(game, nullptr, goal).empty());                          // no match is up
  CHECK(rule_note(game, s.state, *con.cvars().find("sv_motd")).empty());  // no rule of its own
  con.execute("goal 50.0\n");
  CHECK(rule_note(game, s.state, goal).empty());  // the same number
  con.execute("goal 50\n");
  CHECK(sync_created(con, c, game, s.state) == 1);
  server_close(s);
}

// The console's sv_cheats is the server's: the game reads it at `create`, and hears of it moved.
TEST(cheats_allowed_on_the_console_or_the_command_line_reach_the_game) {
  static int opened = -1, heard = -1;
  static const auto sample_create = sample_game().create;
  ServerGame game = sample_game();
  game.create = [](const ServerConfig& c, std::string& error) {
    opened = c.cheats;
    return sample_create(c, error);
  };
  game.configured = [](void*, const ServerConfig& now, std::string&) {
    heard = now.cheats;
    return true;
  };
  ge::console::Console con(true);
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con, {"+set", "sv_cheats", "1"}, c, cfg, game, error), error);
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport port;
  ge::net::open_sim_transport(port, net, ge::net::sim_address(1, 27500));
  Server s;
  CHECK_MSG(server_open(s, game, c, &port, nullptr, error), error);
  CHECK(opened == 1);
  con.execute("sv_cheats 0\n");
  CHECK_MSG(server_configured(s, c, error), error);
  CHECK(heard == 0 && s.config.cheats == 0);
  server_close(s);
}

// The core's own settings moved while a server runs: its status, its listing and its game go by the
// new ones; what a server opens with stays, and a refused value changes nothing.
TEST(a_core_setting_changed_on_the_console_reaches_the_running_server_and_its_game) {
  static std::string password;
  static double timeout_s = 0;
  ServerGame game = sample_game();
  game.default_timeout_s = 200;
  game.configured = [](void*, const ServerConfig& now, std::string& error) {
    if (now.timeout_s == 13) {
      error = "sv_timeout 13 is not for this game";
      return false;
    }
    password = now.password;
    timeout_s = now.timeout_s;
    return true;
  };
  ge::console::Console con(true);
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con, {"+set", "sv_map", "ring"}, c, cfg, game, error), error);
  CHECK(c.timeout_s == 200);  // the game's own default
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport port;
  ge::net::open_sim_transport(port, net, ge::net::sim_address(1, 27500));
  Server s;
  CHECK_MSG(server_configured(s, c, error), error);  // no server is open: nothing to tell
  CHECK_MSG(server_open(s, game, c, &port, nullptr, error), error);
  CHECK(!server_public_status(s).locked);

  con.execute("sv_password secret; sv_hostname After; sv_timeout 40; rcon_password far\n");
  con.execute("sv_map elsewhere\n");
  CHECK_MSG(server_configured(s, c, error), error);
  CHECK(password == "secret" && timeout_s == 40);
  const ge::net::Status st = server_public_status(s);
  CHECK(st.locked && st.name == "After");
  CHECK(std::string(s.hosting.advert.name) == "After");
  CHECK((s.hosting.advert.flags & ge::net::kAdvertLocked) != 0);
  CHECK(s.config.rcon_password == "far");
  CHECK(s.config.map == "ring");  // the map the server opened with

  con.execute("sv_password \"\"; sv_timeout 13\n");  // the game refuses it: all as it was
  CHECK(!server_configured(s, c, error) && error == "sv_timeout 13 is not for this game");
  CHECK(password == "secret" && server_public_status(s).locked && s.config.timeout_s == 40);
  con.execute("sv_timeout 50; sv_floodprot fast\n");  // the core refuses it
  CHECK(!server_configured(s, c, error) && error.find("sv_floodprot") == 0);
  CHECK(password == "secret" && timeout_s == 40);
  con.execute("sv_floodprot \"4 2 3\"\n");
  CHECK_MSG(server_configured(s, c, error), error);
  CHECK(password.empty() && timeout_s == 50 && !server_public_status(s).locked);
  CHECK((s.hosting.advert.flags & ge::net::kAdvertLocked) == 0);

  // On the running host a refused value goes back to the last one taken, and only that one.
  TakenSettings taken;
  CHECK(server_take_settings(s, c, con.cvars(), taken).empty() && !taken.empty());
  con.execute("sv_password again; sv_timeout 13; sv_hostname Later\n");
  const std::string why = server_take_settings(s, c, con.cvars(), taken);
  CHECK_MSG(why == "sv_timeout 13 is not for this game. sv_timeout is 50 again.", why);
  CHECK(con.cvars().find("sv_timeout")->value == "50" && c.timeout_s == 50);
  CHECK(password == "again" && server_public_status(s).name == "Later");
  con.execute("sv_timeout 13; sv_floodprot fast\n");  // two at once: both back
  CHECK(!server_take_settings(s, c, con.cvars(), taken).empty());
  CHECK(c.timeout_s == 50 && c.floodprot == "4 2 3");
  con.execute("sv_timeout 60\n");  // and nothing stands in a later change's way
  CHECK(server_take_settings(s, c, con.cvars(), taken).empty() && timeout_s == 60);
  server_close(s);
}

// A game that takes the core's game speed has timescale and fixedtime on its server, as cheats
// bound to the config; one that does not (it has none, or names them itself) has neither.
TEST(a_game_takes_the_cores_game_speed_by_asking) {
  ServerGame game = sample_game();
  ServerConfig c;
  ge::console::Cvars plain(true);
  add_server_cvars(plain, c, game);
  CHECK(plain.find("timescale") == nullptr && plain.find("fixedtime") == nullptr);
  game.game_speed = true;
  ServerConfig fast;
  ge::console::Cvars cv(true);
  add_server_cvars(cv, fast, game);
  CHECK(cv.find("timescale") != nullptr && cv.find("fixedtime") != nullptr);
  cv.set("sv_cheats", "1", ge::console::Source::local);
  cv.set("timescale", "2", ge::console::Source::local);
  CHECK(fast.speed.timescale == 2 && ge::loop::wall_seconds(fast.speed, 0.1) == 0.05);
}

// A rule the running game refuses goes back on the console, and the game never plays by it.
TEST(a_refused_rule_goes_back_in_the_running_game_too) {
  ServerGame game = sample_game();
  const GameRule rules[] = {{"goal", "The cell the players run to."}};
  game.rules = rules;
  game.rule_count = 1;
  static const auto sample_configured = sample_game().configured;
  game.configured = [](void* state, const ServerConfig& next, std::string& error) {
    if (const auto goal = next.rules.find("goal");
        goal != next.rules.end() && goal->second == "66") {
      error = "goal 66 is not for this game";
      return false;
    }
    return sample_configured == nullptr || sample_configured(state, next, error);
  };
  ge::console::Console con(true);
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con, {"--offline", "+set", "goal", "30"}, c, cfg, game, error), error);
  sync_created(con, c, game, nullptr);
  Server s;
  CHECK_MSG(server_open(s, game, c, nullptr, nullptr, error), error);
  TakenSettings taken;
  CHECK(server_follow_console(s, con, c, taken).empty());
  con.execute("goal 40\n");
  CHECK(server_follow_console(s, con, c, taken).empty() && goal_of(game, s) == "40");
  con.execute("goal 66\n");
  const std::string why = server_follow_console(s, con, c, taken);
  CHECK_MSG(why == "goal 66 is not for this game. goal is 40 again.", why);
  CHECK(con.cvars().find("goal")->value == "40" && goal_of(game, s) == "40");
  con.execute("goal 50\n");
  CHECK(server_follow_console(s, con, c, taken).empty() && goal_of(game, s) == "50");
  server_close(s);
}
