// Quake III Arena's dedicated server (games/q3/net/q3_dedicated.hpp): the server core opens the
// game on a port, a client of the game's own protocol joins the map named, the console sets the
// rules' settings and changes the map under him, a vote's map is served, a kick drops him; the
// game's row in the network's module table.
//
// ge:summary Tests of Quake III Arena's dedicated server and its network module row
// ge:keywords q3 dedicated server-game map-change vote kick settings module-row test
// ge:skill net shooter
#include <filesystem>
#include <fstream>

#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated_internal.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

using namespace shooters_edge::net;

namespace {

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

// Two maps of the game's family under `root`'s base folder, each with two spawn spots.
void write_maps(const fs::path& root) {
  namespace br = ge::bsp;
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
  std::string printed, dropped;  // the console's lines; why the client was last let go
  std::string commands;          // the server's commands the client was sent, a line each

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
        if (e.kind == Q3ClientEvent::Kind::snapshot) {
          snapshot_ms = now;
        } else if (e.kind == Q3ClientEvent::Kind::dropped) {
          dropped = e.text;
        } else if (e.kind == Q3ClientEvent::Kind::command) {
          commands += e.text + "\n";
        }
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
    return ge::gen3::packet_info_value(join->end.stream.game.strings[kQ3CsServerInfo], "mapname");
  }
};

}  // namespace

TEST(the_dedicated_server_serves_a_map_by_name_and_its_console_runs_the_match) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated";
  ge::test::clear_dir(root);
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
  CHECK(ge::gen3::packet_info_value(t.join->end.stream.game.strings[kQ3CsServerInfo],
                                    "sv_hostname") == "Tested");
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
  CHECK(game.rule_now(t.server.state, "fraglimit") == "7");  // what the console says of the match
  CHECK(game.rule_now(t.server.state, "nosuch").empty());
  CHECK_MSG(t.printed.find("g_gametype will be \"1\" from the next map on.") != std::string::npos,
            t.printed);
  CHECK(t.serve().game->set.frag_limit == 7 && t.serve().game->set.speed == 400);
  CHECK(t.serve().game->set.game_type == 0);
  CHECK(ge::gen3::packet_info_value(t.join->end.stream.game.strings[kQ3CsServerInfo],
                                    "fraglimit") == "7");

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
  CHECK_MSG(ge::gen3::packet_info_value(told, "sv_maxPing") == "250" &&
                ge::gen3::packet_info_value(told, "sv_floodProtect") == "0",
            told);
  CHECK(ge::gen3::packet_info_value(told, "sv_privateClients") == "0" &&
        ge::gen3::packet_info_value(told, "sv_maxRate") == "0");
  CHECK(t.type("sv_timeout 200") && t.type("sv_maxping 0") && t.type("sv_floodprotect 1"));

  // What the level tells every client, and what one player told the server, a key a line.
  t.printed.clear();
  CHECK(t.type("systeminfo") && t.type("dumpuser WALKER") && t.type("heartbeat"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("System info settings:\nsv_serverid ") != std::string::npos, t.printed);
  CHECK(t.printed.find("userinfo\n--------\n") != std::string::npos);
  CHECK_MSG(t.printed.find("\nname                Walker\n") != std::string::npos, t.printed);
  CHECK(t.printed.find("\nrate                25000\n") != std::string::npos);

  // The server info a key a line; `status` with every column a client's row has.
  t.printed.clear();
  CHECK(t.type("sv_keywords \"duel;late\"") && t.type("serverinfo") && t.type("status"));
  t.run(0.2);
  CHECK_MSG(t.printed.find("Server info settings:\nsv_hostname ") != std::string::npos, t.printed);
  CHECK(t.printed.find("num score ping name            lastmsg address               qport rate\n"
                       "--- ----- ---- --------------- ------- --------------------- ----- -----\n"
                       "  0     0 ") != std::string::npos);
  CHECK_MSG(t.printed.find(" Walker          ") != std::string::npos &&
                t.printed.find(" 25000\n") != std::string::npos,
            t.printed);
  {
    const std::string& now = t.join->end.stream.game.strings[kQ3CsServerInfo];
    CHECK_MSG(ge::gen3::packet_info_value(now, "sv_keywords") == "duellate", now);
    CHECK(ge::gen3::packet_info_value(now, "version").find("ShootersEdge") == 0);
  }
  // The channel watched on the console.
  t.printed.clear();
  CHECK(t.type("showpackets 1"));
  t.run(0.2);
  CHECK(t.type("showpackets 0"));
  CHECK_MSG(
      t.printed.find(" in: ") != std::string::npos && t.printed.find(" out: ") != std::string::npos,
      t.printed);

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
  // What only the server writes: the map file's checksum, that a match runs; a hand is refused.
  t.printed.clear();
  CHECK(t.type("sv_mapchecksum") && t.type("sv_running 0") && t.type("sv_running"));
  CHECK(t.type("sv_paused") && t.type("sv_padpackets 12"));
  t.connect();
  t.run(3);
  CHECK_MSG(t.printed.find("sv_mapchecksum is \"\"") == std::string::npos &&
                t.printed.find("sv_mapchecksum is \"") != std::string::npos,
            t.printed);
  CHECK_MSG(t.printed.find("sv_running is \"1\"") != std::string::npos, t.printed);
  CHECK(t.printed.find("sv_paused is \"0\"") != std::string::npos);
  // Snapshots padded with operations that do nothing are read all the same.
  CHECK(t.serve().host.end.config.pad_packets == 12);
  CHECK(game.seated(t.server.state) == 1 && t.join->end.stage == Q3ClientStage::active);
  CHECK(t.type("sv_padpackets 0") && t.type("clientkick 0"));
  t.run(3);

  // The level clock near its end: everyone is let go and the next map starts it from nothing.
  t.connect();
  t.run(3);
  t.serve().time = 0x70000000;
  t.dropped.clear();
  t.run(1);
  CHECK_MSG(t.dropped.find("time wrapping") != std::string::npos, t.dropped);
  CHECK_MSG(t.serve().time < 60000, std::to_string(t.serve().time));
  CHECK(t.serve().running && game.seated(t.server.state) == 0);
  t.run(3);

  // The server emptied by a word, then by the setting, which reads 0 again; it stays up.
  for (const char* line : {"killserver", "sv_killserver 1"}) {
    t.connect();
    t.run(3);
    CHECK(game.seated(t.server.state) == 1);
    t.printed.clear();
    CHECK(t.type(line));
    t.run(1);
    CHECK_MSG(game.seated(t.server.state) == 0, line);
    CHECK_MSG(t.printed.find("Everyone was let go: ") != std::string::npos, t.printed);
    CHECK(t.join->end.stage != Q3ClientStage::active);
    CHECK_MSG(
        t.dropped.find(line[0] == 'k' ? "killserver" : "Server was killed.") != std::string::npos,
        t.dropped);
  }
  t.printed.clear();
  CHECK(t.type("sv_killserver"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("sv_killserver is \"0\"") != std::string::npos, t.printed);
  gs::server_close(t.server);
  ge::test::clear_dir(root);
}

// A server started over a mod folder serves that folder's maps and says so: to browsers as
// `game`, to clients as the system info's `fs_game`, which the game's own client switches to.
// The player on this machine, whose window started the server, is not kicked: by name everyone
// is told so, by number too; with `all` they are passed by quietly.
TEST(the_player_on_this_machine_cannot_be_kicked) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_host";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  const gs::ServerGame& game = q3_dedicated_game();
  t.connect();
  t.run(3);
  CHECK(game.seated(t.server.state) == 1);
  // The simulated network has no loopback: the slot is taken for this machine's while the kicks
  // are typed, then given its own place back so what it was sent arrives.
  ge::net::Address& at = t.serve().host.end.slots[0].address;
  const ge::net::Address own = at;
  at = gn::ipv4(127, 0, 0, 1, kPortQ3);
  CHECK(t.type("kick walker"));
  at = own;
  t.run(1);
  CHECK(game.seated(t.server.state) == 1);
  CHECK_MSG(t.commands.find("Cannot kick host player") != std::string::npos, t.commands);
  t.commands.clear();
  at = gn::ipv4(127, 0, 0, 1, kPortQ3);
  CHECK(t.type("kick all"));
  at = own;
  t.run(1);
  CHECK(game.seated(t.server.state) == 1 && t.join->end.stage == Q3ClientStage::active);
  CHECK(t.commands.find("Cannot kick host player") == std::string::npos);
  at = gn::ipv4(127, 0, 0, 1, kPortQ3);
  CHECK(t.type("clientkick 0"));
  at = own;
  t.run(1);
  CHECK(game.seated(t.server.state) == 1);
  CHECK(t.commands.find("Cannot kick host player") != std::string::npos);
  gs::server_close(t.server);
  ge::test::clear_dir(root);
}

TEST(a_mod_folder_is_served_over_the_base_game_and_told_to_clients_and_browsers) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_mod";
  ge::test::clear_dir(root);
  write_maps(root);
  fs::create_directories(root / "arena" / "maps");
  fs::copy_file(root / "baseq3" / "maps" / "hall.bsp", root / "arena" / "maps" / "pit.bsp");
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "pit";
  c.mod = "arena";
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active && t.told_map() == "pit");
  const std::string& system = t.join->end.stream.game.strings[kQ3CsSystemInfo];
  CHECK_MSG(ge::gen3::packet_info_value(system, "fs_game") == "arena", system);
  CHECK(q3_server_browse_facts(t.serve().host.end).game_folder == "arena");
  CHECK(t.type("map hall"));  // the base game's maps are under it still
  t.run(4);
  CHECK(t.told_map() == "hall");
  gs::server_close(t.server);
  ge::test::clear_dir(root);

  // The base game alone tells no folder.
  write_maps(root);
  c.map = "hall";
  c.mod = "";
  Table plain;
  if (!plain.open(c)) return;
  CHECK(ge::gen3::packet_info_value(plain.serve().host.end.game.strings[kQ3CsSystemInfo], "fs_game")
            .empty());
  gs::server_close(plain.server);
  ge::test::clear_dir(root);
}

// A mod folder's own compiled rules are the match's; the base folder's are never taken for them,
// and a mod's rules that do not load keep the server from starting, saying why.
TEST(a_mod_folders_own_rules_are_taken_and_the_base_games_are_not) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_mod_rules";
  ge::test::clear_dir(root);
  write_maps(root);
  fs::create_directories(root / "baseq3" / "vm");
  std::ofstream(root / "baseq3" / "vm" / "qagame.qvm", std::ios::binary) << "not a module";
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  Table base;
  if (!base.open(c)) return;
  CHECK(base.serve().game->module == nullptr);  // the base game's rules are ours
  gs::server_close(base.server);

  fs::create_directories(root / "arena" / "vm");
  std::ofstream(root / "arena" / "vm" / "qagame.qvm", std::ios::binary) << "not a module";
  c.mod = "arena";
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gs::Server server;
  std::string error;
  CHECK(!gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error));
  CHECK_MSG(error.find("the mod's own rules") != std::string::npos, error);
  ge::test::clear_dir(root);
}

// A window that makes a large level is silent for many seconds, then plays on: the link under
// the session waits as long as the game itself would.
TEST(devmap_serves_a_map_with_the_cheats_on_and_the_next_plain_map_has_them_off) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_devmap";
  ge::test::clear_dir(root);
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
  CHECK(ge::gen3::packet_info_value(t.join->end.stream.game.strings[kQ3CsSystemInfo],
                                    "sv_cheats") == "1");
  CHECK(t.type("map yard"));
  t.run(3);
  CHECK(t.told_map() == "yard" && !t.serve().game->set.cheats);
  // The window's `devmap`: the word beside a map as a setting, on a running server and a new one.
  CHECK(t.type("map hall cheats 1"));
  t.run(3);
  CHECK(t.told_map() == "hall" && t.serve().game->set.cheats);
  CHECK(t.type("map yard"));
  t.run(3);
  CHECK(!t.serve().game->set.cheats);
  gs::server_close(t.server);
  c.rules["cheats"] = "1";
  Table fresh;
  if (!fresh.open(c)) return;
  fresh.stall(1);
  CHECK(fresh.serve().game->set.cheats);
  gs::server_close(fresh.server);
  ge::test::clear_dir(root);
}

// The console's `sv_cheats` is the match's: from the start, over a plain `map`, and as it moves.
TEST(the_console_s_sv_cheats_holds_on_every_map_until_it_is_moved) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_cheats";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "yard";
  c.maxclients = 4;
  c.cheats = 1;
  Table t;
  if (!t.open(c)) return;
  t.stall(1);
  CHECK(t.serve().game->set.cheats);
  CHECK(t.type("map hall"));
  t.stall(1);
  CHECK(t.serve().game->set.cheats);
  std::string error;
  c.cheats = 0;
  CHECK_MSG(gs::server_configured(t.server, c, error), error);
  CHECK(!t.serve().game->set.cheats);
  gs::server_close(t.server);
  ge::test::clear_dir(root);
}

// A launcher's one line: the settings after the map's name hold from the map's start.
TEST(settings_after_the_map_s_name_hold_from_its_start) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_map_rules";
  ge::test::clear_dir(root);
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
  const size_t before = t.printed.size();
  CHECK(t.type("map hall g_gametype \"3\" fraglimit 7"));
  t.run(3);
  // The sessions kept under free for all are cleared for the team game.
  CHECK_MSG(t.printed.find("Gametype changed", before) != std::string::npos, t.printed);
  CHECK(t.serve().map_name == "hall");
  CHECK_MSG(t.serve().game->set.game_type == 3, std::to_string(t.serve().game->set.game_type));
  CHECK(ge::gen3::packet_info_value(t.serve().host.end.game.strings[kQ3CsServerInfo],
                                    "fraglimit") == "7");
  gs::server_close(t.server);
  ge::test::clear_dir(root);
}

TEST(the_single_player_words_serve_the_ladders_game_and_a_plain_map_leaves_it) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_spmap";
  ge::test::clear_dir(root);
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
  for (const char* word : {"spmap", "spdevmap"}) {
    CHECK(t.type("g_dowarmup 1"));  // the single-player game turns it off
    CHECK(t.type(std::string(word) + " hall"));
    t.run(3);
    const auto& set = t.serve().game->set;
    CHECK_MSG(t.serve().map_name == "hall", word);
    CHECK_MSG(set.game_type == ge::classic::kQ3GameSinglePlayer && !set.cheats, word);
    CHECK_MSG(!set.do_warmup, word);
    CHECK(ge::gen3::packet_info_value(t.serve().host.end.game.strings[kQ3CsServerInfo],
                                      "g_gametype") == "2");
    CHECK(t.type("map yard"));  // back to free for all
    t.run(3);
    CHECK_MSG(t.serve().game->set.game_type == 0, word);
  }
  // The ladder's own server: hidden from challenges and info asks until killserver.
  CHECK(!t.serve().host.end.config.single_player_active);
  CHECK(t.type("ui_singlePlayerActive 1"));
  t.run(1);
  CHECK(t.serve().host.end.config.single_player_active);
  CHECK(t.type("killserver"));
  t.run(1);
  CHECK(!t.serve().host.end.config.single_player_active);
  gs::server_close(t.server);  // its files let go first: a system may refuse to remove open ones
  ge::test::clear_dir(root);
}

TEST(a_server_nobody_named_is_noname_and_its_seats_change_while_it_runs) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_seats";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  ge::console::Cvars cvars(true);  // the settings the dedicated binary reads its config through
  gs::add_server_cvars(cvars, c, q3_dedicated_game());
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  const auto told = [&](const char* key) {
    return ge::gen3::packet_info_value(t.join->end.stream.game.strings[kQ3CsServerInfo], key);
  };
  CHECK_MSG(told("sv_hostname") == "noname", told("sv_hostname"));
  CHECK(told("sv_maxclients") == "4");

  // Fewer seats: his is the first, so they go; more come back as free seats after the last.
  std::string error;
  CHECK_MSG(gs::server_set_seats(t.server, 2, error), error);
  t.run(0.5);
  CHECK(t.serve().host.end.slots.size() == 2 && t.serve().game->set.max_clients == 2);
  CHECK(told("sv_maxclients") == "2");
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK_MSG(gs::server_set_seats(t.server, 6, error), error);
  t.run(0.5);
  CHECK(t.serve().host.end.slots.size() == 6 && told("sv_maxclients") == "6");

  // A seat past the count asked for is held: the seats stay, and why is said.
  Q3ServerEnd& end = t.serve().host.end;
  CHECK(end.slots[0].state != Q3SlotState::free);
  std::swap(end.slots[0], end.slots[4]);
  CHECK(!q3_server_set_seats(end, 3, error));
  CHECK_MSG(error.find("past 3") != std::string::npos, error);
  CHECK(end.slots.size() == 6);
  std::swap(end.slots[0], end.slots[4]);
  gs::server_close(t.server);
  fs::remove_all(root);
}

TEST(only_bots_on_the_server_rest_the_match_until_a_player_connects) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_rest";
  fs::remove_all(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  CHECK(q3_dedicated_game().game_speed);  // timescale and fixedtime are the core's
  t.stall(0.5);
  CHECK(!t.server.resting);                     // nobody on: nothing to rest
  t.serve().host.end.bots |= uint64_t{1} << 3;  // a bot in a slot no client holds
  CHECK(q3_dedicated_game().seated(t.server.state) == 1);
  CHECK(q3_dedicated_game().people(t.server.state) == 0);
  t.stall(0.5);
  CHECK(t.server.resting && t.serve().resting);
  const int32_t still = t.serve().time;
  t.stall(1);
  CHECK(t.serve().time == still);  // the level's clock stands
  t.connect();  // the port is still read: the connection is taken and the match goes on
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK(!t.server.resting && !t.serve().resting);
  CHECK(t.serve().time > still + 1000);
  CHECK(q3_dedicated_game().people(t.server.state) == 1);
  CHECK(q3_dedicated_game().seated(t.server.state) == 2);
  // The game speed is told in the system info, and again when it moves.
  const auto told_speed = [&t] {
    return ge::gen3::packet_info_value(t.join->end.stream.game.strings[kQ3CsSystemInfo],
                                       "timescale");
  };
  CHECK_MSG(told_speed() == "1", told_speed());
  q3_dedicated_game().speed(t.server.state, ge::loop::GameSpeed{.timescale = 0.5});
  t.run(1);
  CHECK_MSG(told_speed() == "0.5", told_speed());
  // The game's spelling of the core's resetall.
  const gs::ServerGame& game = q3_dedicated_game();
  CHECK(game.command_name_count == 1 && std::string(game.command_names[0].name) == "cvar_restart" &&
        std::string(game.command_names[0].command) == "resetall");
  // The game module's words: our own rules play here.
  CHECK(t.type("vminfo"));
  CHECK(t.type("vmprofile"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("the server's own rules, built in") != std::string::npos, t.printed);
  CHECK(t.printed.find("no game module to profile") != std::string::npos);
  gs::server_close(t.server);
  fs::remove_all(root);
}

TEST(a_remote_console_line_runs_on_the_dedicated_server_and_its_words_come_back) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_rcon";
  ge::test::clear_dir(root);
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
    const std::vector<uint8_t> packet = ge::gen3::oob_text(text);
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
  ge::test::clear_dir(root);
}

TEST(the_dedicated_servers_console_is_told_of_masters_connects_and_packs_asked_for) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_notes";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.rules["sv_protocol"] = "classic";
  c.created["sv_master1"] = "10.0.0.9:27950";
  c.created["sv_pure"] = "0";
  c.created["sv_allowdownload"] = "0";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(2);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  // The master looked up, where it is, and a beat to it.
  CHECK_MSG(
      t.printed.find("Looking up the master 10.0.0.9:27950.") != std::string::npos &&
          t.printed.find("The master 10.0.0.9:27950 is at 10.0.0.9:27950.") != std::string::npos &&
          t.printed.find("Telling the master 10.0.0.9:27950 this server is up.") !=
              std::string::npos,
      t.printed);
  // The connect, with the handshake's round trip.
  CHECK_MSG(t.printed.find("Client 0 connecting, its challenge answered in ") != std::string::npos,
            t.printed);
  // A pack asked for that the server will not send: the console hears why, and the client is
  // told it may play without it on a server that checks nothing.
  q3_client_command(t.join->end, "download baseq3/extra.pk3");
  t.run(1);
  CHECK_MSG(t.printed.find("Client 0 asked for \"baseq3/extra.pk3\": This server does not send "
                           "files.") != std::string::npos &&
                t.printed.find("cl_allowDownload 0") != std::string::npos,
            t.printed);
  ge::test::clear_dir(root);
}

// SERVER LISTS: LAN ONLY (`sv_public 0`): the master is still looked up, but never told.
TEST(a_server_for_this_network_alone_tells_no_master_it_is_up) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_lan";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.rules["sv_protocol"] = "classic";
  c.created["sv_master1"] = "10.0.0.9:27950";
  c.created["sv_public"] = "0";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(2);
  CHECK_MSG(t.printed.find("The master 10.0.0.9:27950 is at") != std::string::npos &&
                t.printed.find("Telling the master") == std::string::npos,
            t.printed);
  ge::test::clear_dir(root);
}

// A release build's server reports to the community's masters by default; any other (a debug
// build, a test, a lab) to none. The setting is read without a frame, so nothing is looked up.
TEST(a_shipped_release_server_defaults_to_the_community_masters_and_others_to_none) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_masters";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  const auto told = [&c](bool shipped) {
    q3_ship_masters(shipped);
    Table t;
    std::string out;
    if (!t.open(c)) return out;
    for (const char* name : {"sv_master1", "sv_master2", "sv_master3", "sv_master4"}) {
      CHECK(t.type(name));
      std::vector<std::string> lines;
      q3_dedicated_game().console_lines(t.server.state, lines);
      for (const std::string& l : lines) out += l + "\n";
    }
    q3_ship_masters(false);
    gs::server_close(t.server);
    return out;
  };
  const std::string plain = told(false);
  for (const char* host : kQ3CommunityMasters)
    CHECK_MSG(plain.find(host) == std::string::npos, plain);
  const std::string shipped = told(true);
  for (const char* host : kQ3CommunityMasters)
    CHECK_MSG(shipped.find(host) != std::string::npos, shipped);
  CHECK(std::size(kQ3CommunityMasters) == 3);
  ge::test::clear_dir(root);
}

// The dedicated server's console speaks to the players as `console:`, and lists the files the
// game reads: the search path, a folder, a filter, and where one file is.
TEST(the_dedicated_servers_console_says_to_everyone_and_lists_the_games_files) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_files";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(2);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK_MSG(t.printed.find("entered the game\x19\n") != std::string::npos, t.printed);
  CHECK(t.type("say the next map is yard"));
  CHECK(t.type("say"));  // nothing said, nothing sent
  t.run(1);
  CHECK_MSG(t.commands.find("chat \"console: the next map is yard\n\"") != std::string::npos,
            t.commands);
  CHECK_MSG(t.commands.find("console: \n") == std::string::npos, t.commands);
  CHECK_MSG(t.printed.find("server: ") == std::string::npos, t.printed);
  t.printed.clear();
  CHECK(t.type("path"));
  CHECK(t.type("DIR maps bsp"));
  CHECK(t.type("fdir *ya*"));
  CHECK(t.type("whereis maps/hall.bsp"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("Current search path:") != std::string::npos, t.printed);
  CHECK_MSG(t.printed.find("hall.bsp") != std::string::npos &&
                t.printed.find("2 files listed") != std::string::npos,
            t.printed);
  CHECK_MSG(t.printed.find("\nmaps/yard.bsp\n") != std::string::npos, t.printed);
  CHECK_MSG(t.printed.find("maps/hall.bsp (") != std::string::npos, t.printed);
  ge::test::clear_dir(root);
}

TEST(a_client_carried_by_the_link_and_silent_through_a_long_level_load_is_still_in) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_stall";
  ge::test::clear_dir(root);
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
  ge::test::clear_dir(root);
}

TEST(a_dedicated_server_with_no_such_map_says_which_to_name_and_runs_offline_with_one) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_offline";
  ge::test::clear_dir(root);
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
  ge::test::clear_dir(root);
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
  CHECK(m->rulesets()[1].name == "competition");
  CHECK(m->record_tail().size() == 8 && m->weapon_command(3).empty());
}

// A config's own rotation: each map's line is kept in a setting the config made, and names the
// next map's line for the match's end.
TEST(a_configs_chain_of_its_own_settings_rotates_the_maps) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_chain";
  ge::test::clear_dir(root);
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
  ge::test::clear_dir(root);
}

// sv_mapstart's lines run once the server's first map is up and again after each map a `map`
// line starts, never for a ladder's arena (it seats its own bots) nor a map the rotation turns to.
TEST(the_map_start_lines_run_once_a_map_line_starts_a_match) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_mapstart";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.offline = true;
  c.created["sv_mapstart"] = "kick allbots;set nextmap \"map yard\"";
  const gs::ServerGame& game = q3_dedicated_game();
  std::string error;
  void* g = game.create(c, error);
  CHECK_MSG(g != nullptr, error);
  if (g == nullptr) return;
  const auto next = [&] { return q3_dedicated_serve(g).game->set.next_map; };
  const auto settle = [&] {
    for (int i = 0; i < 4; i++) game.frame(g);
  };
  settle();
  CHECK_MSG(next() == "map yard", next());
  CHECK(game.console(g, "set nextmap \"\""));
  settle();
  CHECK(next().empty());  // run once, not each frame
  CHECK(game.console(g, "map yard"));
  settle();
  CHECK_MSG(next() == "map yard", next());
  CHECK(game.console(g, "set nextmap \"\""));
  CHECK(game.console(g, "spmap hall"));
  settle();
  CHECK(next().empty());
  game.destroy(g);
  ge::test::clear_dir(root);
}

// The match log is a file in the base folder, added to match after match; another name moves
// it, an empty one keeps none; and every player is told how long a fixed step is.
TEST(the_match_log_is_kept_as_a_file_and_fixed_steps_are_told) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_log";
  ge::test::clear_dir(root);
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
  CHECK_MSG(ge::gen3::packet_info_value(system, "pmove_fixed") == "1", system);
  CHECK(ge::gen3::packet_info_value(system, "pmove_msec") == "12");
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

// Quake's map on Quake III Arena's server: found in the other install while classic remix is on,
// its cells made brushes and its entities these rules'; with the remix off there is no such map.
TEST(another_games_map_is_served_with_classic_remix_on) {
  namespace br = ge::bsp;
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_remix";
  const fs::path one = root / "one", three = root / "three";
  ge::test::clear_dir(root);
  write_maps(three);
  const ge::classic::content::Profile& quake = ge::classic::content::q1_profile();
  br::Fixture dm = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    dm.entities.push_back(e);
  }
  br::Entity arm;
  arm.pairs = {{"classname", "weapon_rocketlauncher"}, {"origin", "400 200 40"}};
  dm.entities.push_back(arm);
  std::vector<uint8_t> bytes, pack;
  std::string error;
  CHECK_MSG(br::write_bsp(dm, br::Family::v29, &bytes, &error), error);
  fs::create_directories(one / quake.base_dir);
  const auto write = [&](const char* name, std::string_view file, std::vector<uint8_t> data) {
    CHECK_MSG(ge::vfs::write_pak({{std::string(file), std::move(data)}}, &pack, &error), error);
    std::ofstream(one / quake.base_dir / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(pack.data()), std::streamsize(pack.size()));
  };
  write("pak0.pak", "maps/dm9.bsp", bytes);
  write("pak1.pak", quake.full_game, {1});

  gs::ServerConfig c;
  c.root = three.string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(2);
  CHECK(t.type("map dm9"));
  t.run(1);
  CHECK(t.told_map() == "hall");
  CHECK(t.type("set cr_enabled 1"));
  t.run(0.2);
  CHECK_MSG(
      t.printed.find("set fs_basedir_q1, fs_basedir_q2 or fs_basedir_rtcw") != std::string::npos,
      t.printed);
  CHECK(t.type("set fs_basedir_q1 \"" + one.string() + "\""));
  t.run(0.2);
  CHECK_MSG(t.printed.find("Classic remix is on: Quake's maps") != std::string::npos, t.printed);
  CHECK(t.type("map dm9"));
  t.run(3);
  CHECK_MSG(t.told_map() == "dm9", t.printed);
  CHECK(t.serve().game->set.remixed);
  // The rules' reader finds the other game's map file too: the bots make their bot map of it.
  std::string map_file;
  const auto read = detail::q3_dedicated::recorded_reader(detail::q3_dedicated::of(t.server.state));
  CHECK(read("maps/dm9.bsp", map_file) && map_file.size() == bytes.size());
  CHECK(!read("maps/dm8.bsp", map_file));
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK_MSG(ge::gen3::packet_info_value(t.join->end.stream.game.strings[kQ3CsServerInfo],
                                        "cr_enabled") == "1",
            t.printed);
  // The remix's words: the movement at once, the weapons and the bodies with the next map.
  CHECK(t.type("cr_physics q2") && t.type("cr_items q1") && t.type("cr_player_collision q1"));
  t.run(0.5);
  CHECK(t.serve().game->set.physics == "q2" && t.serve().game->set.wear == nullptr);
  CHECK_MSG(t.printed.find("cr_items takes effect on the next map.") != std::string::npos,
            t.printed);
  CHECK(t.type("map hall"));
  t.run(3);
  CHECK(t.serve().game->set.wear != nullptr && t.serve().game->set.body != nullptr);
  CHECK(t.type("cr_enabled 0"));
  t.run(0.5);
  CHECK(t.serve().game->set.physics.empty());
  // Back on a map of its own, nothing is remixed.
  CHECK(t.type("map yard"));
  t.run(3);
  CHECK(t.told_map() == "yard" && !t.serve().game->set.remixed);
  CHECK(t.serve().game->set.wear == nullptr && t.serve().game->set.body == nullptr);
  gs::server_close(t.server);
  fs::remove_all(root);
}

TEST(a_setting_typed_while_the_server_runs_reaches_the_match) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_live";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.hostname = "Before";
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  t.stall(0.5);
  CHECK(t.serve().game->set.password.empty());
  c.hostname = "After";
  c.password = "secret";
  c.rcon_password = "keeper";
  c.timeout_s = 40;
  std::string error;
  CHECK_MSG(detail::q3_dedicated::configured(t.server.state, c, error), error);
  t.stall(0.5);
  CHECK(t.serve().game->set.password == "secret");
  CHECK(t.serve().config.host_name == "After");
  CHECK(t.serve().host.end.config.rcon_password == "keeper");
  CHECK(detail::q3_dedicated::of(t.server.state).set.timeout_s == 40);
  t.connect();
  t.run(3);
  CHECK(t.join->end.stage != Q3ClientStage::active);  // he gave no password
  c.password.clear();
  CHECK_MSG(detail::q3_dedicated::configured(t.server.state, c, error), error);
  t.join = std::make_unique<Q3Join>();
  t.connect();
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  gs::server_close(t.server);
  fs::remove_all(root);
}

// The window's own match (recorded controls, client/window/main_controls.cpp): where its player
// stands is read off the served game, and he is stood there again.
TEST(a_served_player_is_read_and_stood_where_a_recording_began) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_dedicated_place";
  ge::test::clear_dir(root);
  write_maps(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  shooters_edge::server::PlayerPlace was;
  CHECK(!q3_served_player(t.server.state, 0, was));  // nobody has joined
  t.connect();
  t.run(3);
  CHECK(q3_served_player(t.server.state, 0, was));
  CHECK(!was.dead && was.liquid == 0 && was.health > 100 && was.eye == 26);
  CHECK(!was.on_ground && was.velocity.z < 0);  // the hall has no floor under him
  shooters_edge::server::PlayerPlace to = was;
  to.origin.x += 16;
  to.view = {10, 45, 0};
  to.velocity = {};
  CHECK(q3_serve_player_at(t.server.state, 0, to));
  shooters_edge::server::PlayerPlace now;
  CHECK(q3_served_player(t.server.state, 0, now));
  CHECK(now.origin.x == to.origin.x && now.velocity.x == 0);
  CHECK(std::abs(now.view.y - 45) < 0.02f && std::abs(now.view.x - 10) < 0.02f);
  CHECK(!q3_serve_player_at(t.server.state, 3, to));
  CHECK(!q3_serve_player_at(t.server.state, -1, to));
  gs::server_close(t.server);
  fs::remove_all(root);
}
