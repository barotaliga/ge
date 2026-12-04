// Quake III Arena's dedicated server (q3/net/q3_dedicated.hpp): the server core opens the game
// on a port, a client of the game's own protocol joins the map named, the console sets the
// rules' settings and changes the map under him, a vote's map is served, a kick drops him; the
// game's row in the network's module table.
//
// ge:summary Tests of Quake III Arena's dedicated server and its network module row
// ge:keywords q3 dedicated server-game map-change vote kick settings module-row test
// ge:skill net shooter
#include <filesystem>
#include <fstream>

#include "brush/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/q1/net/qw_remote.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_host.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"

using namespace shooters_edge::net;

namespace {

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

// Two maps of the game's family under `root`'s base folder, each with two spawn spots.
void write_maps(const fs::path& root) {
  namespace br = ge::brush;
  br::Fixture halls = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    halls.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &bytes, &error), error);
  fs::create_directories(root / "baseq3" / "maps");
  for (const char* name : {"hall.bsp", "yard.bsp"})
    std::ofstream(root / "baseq3" / "maps" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

// A server on a simulated port with one client of the game's own protocol.
struct Table {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, mine;
  gs::Server server;
  std::unique_ptr<Q3Join> join = std::make_unique<Q3Join>();
  int32_t next_move = 0, snapshot_ms = 0;
  std::string printed;

  bool open(const gs::ServerConfig& c) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
    std::string error;
    const bool ok = gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error);
    CHECK_MSG(ok, error);
    return ok && server.state != nullptr;
  }
  void connect(bool native = false) {
    Q3ClientConfig cc;
    cc.info = "\\name\\Walker\\rate\\25000\\snaps\\20";
    cc.packs = serve().host.end.packs;
    q3_join_start(*join, mine, cc, gn::sim_address(0, kPortQ3), native, 7, server.now_us);
  }
  // The server alone for a while: the client's machine is busy (making a level) and says nothing.
  void stall(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      gn::sim_advance(net, server.now_us);
      gs::server_frame(server);
    }
  }
  void run(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int32_t now = int32_t(server.now_us / 1000);
      gn::sim_advance(net, server.now_us);
      q3_join_frame(*join, server.now_us);
      for (const Q3ClientEvent& e : join->end.events)
        if (e.kind == Q3ClientEvent::Kind::snapshot) snapshot_ms = now;
      join->end.events.clear();
      if (join->end.stage >= Q3ClientStage::primed && now >= next_move) {
        next_move = now + 10;
        q3_client_move(join->end, q3_scripted_move(join->end, 0, now, snapshot_ms, true), now);
      }
      q3_join_flush(*join, server.now_us);
      gs::server_frame(server);
      std::vector<std::string> lines;
      q3_dedicated_game().console_lines(server.state, lines);
      for (const std::string& l : lines) printed += l + "\n";
    }
  }
  bool type(const std::string& line) { return q3_dedicated_game().console(server.state, line); }
  Q3Serve& serve() { return q3_dedicated_serve(server.state); }
  std::string told_map() {
    return q3_info_value(join->end.stream.game.strings[kQ3CsServerInfo], "mapname");
  }
};

}  // namespace

TEST(the_dedicated_server_serves_a_map_by_name_and_its_console_runs_the_match) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.hostname = "Tested";
  c.maxclients = 4;
  c.maprotation = "yard";
  c.rules["sv_protocol"] = "classic";
  c.created["timelimit"] = "15";  // a `set` before the first map
  c.created["nosuchsetting"] = "1";
  Table t;
  if (!t.open(c)) return;
  const gs::ServerGame& game = q3_dedicated_game();
  CHECK(t.serve().running && t.serve().game->set.time_limit == 15);
  CHECK(t.serve().game->set.dedicated && t.serve().game->set.max_clients == 4);
  t.connect();
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK(t.told_map() == "hall");
  CHECK(q3_info_value(t.join->end.stream.game.strings[kQ3CsServerInfo], "sv_hostname") == "Tested");
  CHECK(game.seated(t.server.state) == 1);
  CHECK_MSG(t.printed.find("Serving the map hall.") != std::string::npos, t.printed);

  // A setting by name: said when asked, set when given, told to the clients; a latched one waits.
  t.printed.clear();
  CHECK(t.type("fraglimit"));
  CHECK(t.type("fraglimit 7"));
  CHECK(t.type("set g_speed 400"));
  CHECK(t.type("g_gametype 1"));
  t.run(0.5);
  CHECK_MSG(t.printed.find("fraglimit is \"20\"") != std::string::npos, t.printed);
  CHECK_MSG(t.printed.find("g_gametype will be \"1\" from the next map on.") != std::string::npos,
            t.printed);
  CHECK(t.serve().game->set.frag_limit == 7 && t.serve().game->set.speed == 400);
  CHECK(t.serve().game->set.game_type == 0);
  CHECK(q3_info_value(t.join->end.stream.game.strings[kQ3CsServerInfo], "fraglimit") == "7");

  // The status: the map, and him by name.
  CHECK(t.type("status"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("map: hall") != std::string::npos, t.printed);
  CHECK_MSG(t.printed.find("Walker") != std::string::npos, t.printed);
  ge::net::Status status;
  game.fill_status(t.server.state, status);
  CHECK(status.map == "hall" && status.mode == std::string("ffa") && status.max_players == 4);
  CHECK(status.players.size() == 1 && status.players[0].name == "Walker");
  std::vector<std::string> names;
  game.maps(t.server.state, names);
  CHECK(std::find(names.begin(), names.end(), "hall") != names.end());
  CHECK(std::find(names.begin(), names.end(), "yard") != names.end());

  // A map no pack holds is said, and the match goes on.
  const uint64_t states = t.join->end.game_states;
  t.printed.clear();
  CHECK(t.type("map nosuch"));
  t.run(0.5);
  CHECK_MSG(t.printed.find("There is no map \"nosuch\" in the game's packs.") != std::string::npos,
            t.printed);
  CHECK(t.join->end.game_states == states && t.serve().running);

  // Another map by name: he is given the new level and plays on; the latched setting is in.
  const int32_t clock = t.serve().time;
  CHECK(t.type("map yard"));
  t.run(3);
  CHECK(t.join->end.game_states == states + 1);
  CHECK(t.told_map() == "yard");
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK(t.serve().game->set.game_type == 1);
  CHECK(t.serve().time > clock);  // the clock goes on from the level before
  CHECK(game.seated(t.server.state) == 1);

  // What the rules ask of their server: a vote's map is served.
  CHECK(t.type("g_gametype 0"));
  q3_client_command(t.join->end, "callvote map hall");
  t.run(6);
  CHECK_MSG(t.told_map() == "hall", t.printed);
  CHECK(t.join->end.game_states == states + 2);
  CHECK(t.serve().game->set.game_type == 0);

  // A match's end with a rotation serves its next map.
  t.serve().asked.emplace_back("vstr nextmap");
  t.run(3);
  CHECK(t.told_map() == "yard");

  // The end's limits are the console's to set.
  CHECK(t.type("sv_timeout 30") && t.type("sv_maxping 250") && t.type("sv_floodprotect 0"));
  t.run(1);
  CHECK(t.serve().host.end.config.timeout_ms == 30000);
  CHECK(t.serve().host.end.config.max_ping == 250 && !t.serve().host.end.config.flood_protect);
  // A browser, and the level's own server info, are told them.
  const std::string& told = t.join->end.stream.game.strings[kQ3CsServerInfo];
  CHECK_MSG(
      q3_info_value(told, "sv_maxPing") == "250" && q3_info_value(told, "sv_floodProtect") == "0",
      told);
  CHECK(q3_info_value(told, "sv_privateClients") == "0" &&
        q3_info_value(told, "sv_maxRate") == "0");
  CHECK(t.type("sv_timeout 200") && t.type("sv_maxping 0") && t.type("sv_floodprotect 1"));

  // What the level tells every client, and what one player told the server, a key a line.
  t.printed.clear();
  CHECK(t.type("systeminfo") && t.type("dumpuser WALKER") && t.type("heartbeat"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("System info settings:\nsv_serverid ") != std::string::npos, t.printed);
  CHECK(t.printed.find("userinfo\n--------\n") != std::string::npos);
  CHECK_MSG(t.printed.find("\nname                Walker\n") != std::string::npos, t.printed);
  CHECK(t.printed.find("\nrate                25000\n") != std::string::npos);

  // A kick by a name no one has says so; by his own, colours and case aside, he is dropped.
  t.printed.clear();
  CHECK(t.type("kick Nobody"));
  t.run(0.2);
  CHECK_MSG(t.printed.find("No player here is named Nobody.") != std::string::npos, t.printed);
  CHECK(game.seated(t.server.state) == 1);
  CHECK(t.type("kick walker"));
  t.run(1);
  CHECK(game.seated(t.server.state) == 0);
  t.connect();
  t.run(3);
  CHECK(game.seated(t.server.state) == 1);

  // A line neither the server nor the rules know is not taken; a kick drops him.
  t.printed.clear();
  CHECK(t.type("clientkick 3"));
  CHECK(t.type("clientkick 0"));
  t.run(3);
  CHECK_MSG(t.printed.find("No client sits in slot 3.") != std::string::npos, t.printed);
  CHECK(t.join->end.stage != Q3ClientStage::active);
  CHECK(game.seated(t.server.state) == 0);
  gs::server_close(t.server);
  fs::remove_all(root);
}

// A window that makes a large level is silent for many seconds, then plays on: the link under
// the session waits as long as the game itself would.
TEST(devmap_serves_a_map_with_the_cheats_on_and_the_next_plain_map_has_them_off) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_devmap";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "yard";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK(t.type("devmap hall"));
  t.run(3);
  CHECK(t.told_map() == "hall" && t.serve().game->set.cheats);
  CHECK(q3_info_value(t.join->end.stream.game.strings[kQ3CsSystemInfo], "sv_cheats") == "1");
  CHECK(t.type("map yard"));
  t.run(3);
  CHECK(t.told_map() == "yard" && !t.serve().game->set.cheats);
  fs::remove_all(root);
}

TEST(a_remote_console_line_runs_on_the_dedicated_server_and_its_words_come_back) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_rcon";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.rcon_password = "secret";
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  gn::Transport admin;  // someone who never joins
  gn::open_sim_transport(admin, t.net, gn::sim_address(2, 30000));
  std::vector<std::string> answers;
  const auto ask = [&](std::string_view text) {
    const std::vector<uint8_t> packet = q3_oob_text(text);
    gn::transport_send(admin, gn::sim_address(0, kPortQ3), packet.data(), packet.size(),
                       t.server.now_us);
    t.stall(0.6);
    uint8_t buffer[2048];
    gn::Address from;
    for (int n;
         (n = gn::transport_receive(admin, buffer, sizeof buffer, from, t.server.now_us)) > 0;)
      answers.emplace_back(reinterpret_cast<const char*>(buffer) + 4, size_t(n) - 4);
  };
  ask("rcon wrong fraglimit 7");
  CHECK(answers.size() == 1 && answers.back() == "print\nBad rconpassword.\n");
  CHECK(t.serve().game->set.frag_limit != 7);
  ask("rcon secret fraglimit 7");
  CHECK(t.serve().game->set.frag_limit == 7);
  ask("rcon secret fraglimit");
  CHECK_MSG(answers.size() == 3 && answers.back().find("fraglimit is \"7\"") != std::string::npos,
            answers.back());
  ask("rcon secret map yard");  // answered at once; the level changes on the server's next pass
  CHECK_MSG(answers.size() == 4 && t.serve().map_name == "yard",
            std::to_string(answers.size()) + " [" + answers.back() + "] " + t.serve().map_name);
  // The settings the server end reads reach it as they are set.
  ask("rcon secret sv_maxrate 8000");
  ask("rcon secret sv_privateclients 2");
  ask("rcon secret sv_privatepassword inner");
  const Q3ServerConfig& told = t.serve().host.end.config;
  CHECK(told.max_rate == 8000 && told.private_clients == 2 && told.private_password == "inner");
  // The server's own console saw who ran what, and never the password.
  std::vector<std::string> lines;
  q3_dedicated_game().console_lines(t.server.state, lines);
  std::string seen;
  for (const std::string& l : lines) seen += l + "\n";
  CHECK_MSG(seen.find("Rcon from ") != std::string::npos &&
                seen.find(": map yard") != std::string::npos &&
                seen.find("Bad rcon from ") != std::string::npos,
            seen);
  CHECK(seen.find("secret") == std::string::npos);
  fs::remove_all(root);
}

TEST(a_client_carried_by_the_link_and_silent_through_a_long_level_load_is_still_in) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_stall";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 4;
  Table t;
  if (!t.open(c)) return;
  t.connect(true);
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK(q3_join_carried(*t.join));
  t.stall(25);
  t.run(8);  // longer than the link alone would have waited for the server's answers
  const uint64_t before = t.join->end.snapshots;
  t.run(2);
  CHECK(!t.join->failed && q3_join_carried(*t.join));
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK_MSG(t.join->end.snapshots > before + 20, std::to_string(t.join->end.snapshots - before));
  CHECK(q3_dedicated_game().seated(t.server.state) == 1);
  gs::server_close(t.server);
  fs::remove_all(root);
}

TEST(a_dedicated_server_with_no_such_map_says_which_to_name_and_runs_offline_with_one) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_offline";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "cellar";
  c.offline = true;
  const gs::ServerGame& game = q3_dedicated_game();
  std::string error;
  CHECK(game.create(c, error) == nullptr);
  CHECK_MSG(error.find("There is no map \"cellar\"") != std::string::npos, error);
  CHECK_MSG(error.find("Name one of the maps under ") != std::string::npos, error);
  c.map = "hall";
  c.maprotation = "yard";
  void* g = game.create(c, error);
  CHECK_MSG(g != nullptr, error);
  if (g == nullptr) return;
  const uint64_t before = game.hash(g);
  const int32_t clock = q3_dedicated_serve(g).time;
  for (int i = 0; i < 200; i++) game.frame(g);  // a second at 5 ms a pass
  CHECK(q3_dedicated_serve(g).time - clock >= 950 && q3_dedicated_serve(g).time - clock <= 1000);
  CHECK(game.hash(g) != before);
  CHECK(game.frame_seconds(g) == 0.005);
  game.destroy(g);
  fs::remove_all(root);
}

TEST(the_module_table_holds_quake_iii_arenas_server_and_says_what_it_does_not_do_yet) {
  const NetModule* m = net_module("q3");
  CHECK(m != nullptr);
  if (m == nullptr) return;
  CHECK(&m->server_game() == &q3_dedicated_game());
  CHECK(m->port == 27960 && std::string(m->base_folder) == "baseq3");
  ModuleTv tv;
  std::string said, error, next;
  CHECK(!m->tv_open(TvOpen{}, tv, said, error, next));
  CHECK(tv.node == nullptr && !error.empty() && !next.empty());
  // The window's join is tests/shooters_edge_q3_remote_test.cpp's; before one, the calls every
  // module is asked are whole.
  Remote remote;
  remote.game = [m] { return m; };
  CHECK(window_module(remote) == m);
  CHECK(remote_state(remote, *m) != nullptr);
  m->remote_teleporters(remote, nullptr);
  m->remote_world(remote, nullptr);
  double progress = 0;
  CHECK(m->remote_foot(remote, progress).empty() && progress == -1);
  CHECK(m->rulesets().empty() && m->record_tail().size() == 8 && m->weapon_command(3).empty());
}

// A config's own rotation: each map's line is kept in a setting the config made, and names the
// next map's line for the match's end.
TEST(a_configs_chain_of_its_own_settings_rotates_the_maps) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_chain";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.offline = true;
  c.created["d1"] = "map yard ; set nextmap vstr d2";
  const gs::ServerGame& game = q3_dedicated_game();
  std::string error;
  void* g = game.create(c, error);
  CHECK_MSG(g != nullptr, error);
  if (g == nullptr) return;
  const auto map_now = [&] {
    ge::net::Status status;
    game.fill_status(g, status);
    return status.map;
  };
  CHECK(map_now() == "hall");
  CHECK(game.console(g, "set d2 \"map hall ; set nextmap vstr d1\""));
  CHECK(game.console(g, "vstr d1"));
  CHECK(map_now() == "yard");
  CHECK(q3_dedicated_serve(g).game->set.next_map == "vstr d2");
  // The match ends: the rules ask for the next map, and the chain turns.
  for (const char* next : {"hall", "yard", "hall"}) {
    q3_dedicated_serve(g).asked.emplace_back("vstr nextmap");
    for (int i = 0; i < 20; i++) game.frame(g);
    CHECK_MSG(map_now() == next, map_now());
  }
  // A line that runs itself is cut off and said.
  CHECK(game.console(g, "set loop vstr loop"));
  CHECK(game.console(g, "vstr loop"));
  std::vector<std::string> said;
  game.console_lines(g, said);
  bool told = false;
  for (const std::string& line : said) told = told || line.find("without end") != std::string::npos;
  CHECK(told);
  game.destroy(g);
  fs::remove_all(root);
}

// The match log is a file in the base folder, added to match after match; another name moves
// it, an empty one keeps none; and every player is told how long a fixed step is.
TEST(the_match_log_is_kept_as_a_file_and_fixed_steps_are_told) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_log";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.created["g_logsync"] = "1";
  c.created["pmove_fixed"] = "1";
  c.created["pmove_msec"] = "12";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(3);
  const auto read = [](const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  };
  const std::string first = read(root / "baseq3" / "games.log");
  CHECK_MSG(first.find("InitGame: \\sv_hostname\\") != std::string::npos, first);
  CHECK(first.find("\\mapname\\hall\\") != std::string::npos);
  CHECK(first.find("ClientBegin: 0") != std::string::npos);
  CHECK(first.find("  0:0") == 0 || first.find("\n  0:0") != std::string::npos);  // the clock
  const std::string system = t.join->end.stream.game.strings[kQ3CsSystemInfo];
  CHECK_MSG(q3_info_value(system, "pmove_fixed") == "1", system);
  CHECK(q3_info_value(system, "pmove_msec") == "12");
  // Another name: the lines from here on go there, the first file as it was.
  CHECK(t.type("g_log other.log"));
  CHECK(t.type("map yard"));
  t.run(1);
  CHECK(read(root / "baseq3" / "games.log").size() >= first.size());
  const std::string second = read(root / "baseq3" / "other.log");
  CHECK_MSG(second.find("InitGame: ") != std::string::npos, second);
  // A restart in place with another game type waiting: the map is started again from its file.
  CHECK(t.type("g_gametype 3"));
  CHECK(t.serve().game->set.game_type == 0);
  CHECK(t.type("map_restart"));
  CHECK(t.serve().game->set.game_type == 3 && t.serve().restart_at == 0);
  // No name: nothing more is written.
  CHECK(t.type("g_log \"\""));
  t.run(0.5);
  const size_t kept = read(root / "baseq3" / "other.log").size();
  CHECK(t.type("map hall"));
  t.run(1);
  CHECK(read(root / "baseq3" / "other.log").size() == kept);
  // The files are removed with the temp folder when another run starts.
}
