// The host page's dedicated server (games/shooters_edge/client/listen/host_dedicated.hpp): the ask
// the page's rules make, a missing server program falling back to hosting in the window, a stand-in
// program started, joined, found again by a second start and stopped, all in a player's words;
// a taken port passed over, and what the window started stopped when it switches games.
//
// ge:summary Tests the host page's dedicated server: the ask, the fallback, start, join and stop
// ge:keywords test hostdedicated stopdedicated dedicated_ask host-page sesv stand-in free_port
// ge:keywords stop_window_servers game-switch port-taken
// ge:skill net testing
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "net/transport.hpp"
#include "server/process.hpp"
#include "server/spawn.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;

namespace {

bool printed(const ge::console::Console& con, const std::string& text) {
  for (const std::string& line : con.output())
    if (line.find(text) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(the_host_pages_rules_are_handed_over_as_a_cfg) {
  cl::DedicatedHost h{"/opt/se/sesv", "/games/install", "/prefs/cli", "/prefs/logs", "q2", 27500};
  const ge::server::SpawnAsk ask =
      cl::dedicated_ask(h, "q2dm1", {{"fraglimit", "20"}, {"maxclients", "8"}});
  CHECK(ask.map == "q2dm1" && ask.root == "/games/install" && ask.state == "/prefs/cli");
  CHECK(ask.extra.size() == 3 && ask.extra[0] == "+set" && ask.extra[1] == "fs_basegame" &&
        ask.extra[2] == "q2");
  CHECK_MSG(ask.cfg == "set fraglimit \"20\"\nset maxclients \"8\"\n", ask.cfg);
  h.base_game = {};
  CHECK(cl::dedicated_ask(h, "dm4", {}).extra.empty());
}

TEST(a_mods_folder_goes_to_the_server_so_it_plays_the_same_files) {
  cl::DedicatedHost h{"/opt/se/sesv", "/games/install", "/prefs/cli", "/prefs/logs", "q3", 27500};
  h.mod = "missionpack";
  const ge::server::SpawnAsk ask = cl::dedicated_ask(h, "mpteam1", {{"g_gametype", "6"}});
  CHECK(ask.extra.size() == 4 && ask.extra[2] == "q3" && ask.extra[3] == "--mod=missionpack");
  CHECK_MSG(ask.cfg == "set g_gametype \"6\"\n", ask.cfg);
}

TEST(the_name_and_password_are_flags_and_the_password_stays_out_of_the_cfg) {
  const cl::DedicatedHost h{"/opt/se/sesv", "/games/install", "/prefs/cli", "/prefs/logs", "",
                            27500};
  const ge::server::SpawnAsk ask = cl::dedicated_ask(h, "dm6",
                                                     {{"fraglimit", "30"},
                                                      {"sv_hostname", "Friday night"},
                                                      {"sv_password", "moon"},
                                                      {"cl_bots", "3"},
                                                      {"sv_lobby", "1"}});
  CHECK(ask.name == "Friday night" && ask.password == "moon");
  CHECK_MSG(ask.cfg == "set fraglimit \"30\"\nset sv_lobby \"1\"\n", ask.cfg);
  CHECK(ask.cfg.find("moon") == std::string::npos);  // nor the bots: they are the window's
}

TEST(no_server_program_hosts_in_the_window_instead) {
  const fs::path root = fs::temp_directory_path() / "ge_se_host_none";
  ge::test::clear_dir(root);
  cl::DedicatedHost h{(root / "sesv").string(),
                      root.string(),
                      (root / "cli").string(),
                      (root / "logs").string(),
                      "",
                      27941};
  ge::console::Console con(false);
  std::string mapped;
  con.add_command("map", "map",
                  [&](ge::console::Console&, const ge::console::Args& a) { mapped = a[1]; });
  cl::add_dedicated_commands(con, h);
  con.execute("hostdedicated dm4 fraglimit 20");
  CHECK(printed(con, "not installed beside the game"));
  CHECK(mapped == "dm4");
  con.execute("hostdedicated dm4 fraglimit");
  CHECK(printed(con, "Name a map, then each rule and its value."));
  con.execute("stopdedicated");
  CHECK(printed(con, "No server you started is running."));
  ge::test::clear_dir(root);
}

TEST(a_game_only_its_own_server_hosts_says_so_and_never_falls_back_to_the_window) {
  const fs::path root = fs::temp_directory_path() / "ge_se_host_only";
  ge::test::clear_dir(root);
  cl::DedicatedHost h{(root / "sesv").string(), root.string(), (root / "cli").string(),
                      (root / "logs").string(), "q3",          27942};
  h.only = true;
  ge::console::Console con(false);
  std::string mapped;
  con.add_command("map", "map",
                  [&](ge::console::Console&, const ge::console::Args& a) { mapped = a[1]; });
  cl::add_dedicated_commands(con, h);
  con.execute("hostdedicated q3dm6");
  CHECK(printed(con, "cannot be started here"));
  CHECK(mapped.empty());  // the window's map would only ask for the server again
  ge::test::clear_dir(root);
}

#ifndef _WIN32

TEST(a_started_server_is_joined_found_again_and_stopped) {
  const fs::path root = fs::temp_directory_path() / "ge_se_host_run";
  ge::test::clear_dir(root);
  fs::create_directories(root);
  const fs::path program = root / "sesv";
  std::ofstream(program) << "#!/bin/sh\necho \"serving $*\"\nexec sleep 600\n";
  fs::permissions(program, fs::perms::owner_all);
  cl::DedicatedHost h{program.string(),
                      root.string(),
                      (root / "cli").string(),
                      (root / "logs").string(),
                      "",
                      27942};
  // The page's BOTS are the window's `sebot` children: handed over, never in the server's cfg.
  std::string bots_at;
  int bots = 0;
  h.sebot_bots = [&](const std::string& server, int n) {
    bots_at = server;
    bots = n;
  };
  ge::console::Console con(false);
  std::string joined;
  con.add_command("connect", "connect",
                  [&](ge::console::Console&, const ge::console::Args& a) { joined = a[1]; });
  cl::add_dedicated_commands(con, h);
  con.execute("hostdedicated dm4 fraglimit 20 cl_bots 3 timelimit 10");
  CHECK_MSG(printed(con, "Started your server on port 27942"),
            con.output().empty() ? "" : con.output().back());
  CHECK(joined == "127.0.0.1:27942");
  CHECK(bots_at == "127.0.0.1:27942" && bots == 3);
  std::vector<ge::server::Hosted> found = ge::server::hosted_list(h.state);
  CHECK(found.size() == 1 && ge::server::hosted_alive(found[0]));
  {
    std::ifstream f(fs::path(h.state) / "server-27942.cfg");
    std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    CHECK_MSG(all == "set fraglimit \"20\"\nset timelimit \"10\"\n", all);
  }
  // A second NEW GAME finds it running and joins it.
  joined.clear();
  con.execute("hostdedicated dm2");
  CHECK(printed(con, "already running on port 27942: joining it"));
  CHECK(joined == "127.0.0.1:27942");
  // A game whose matches are its server's alone changes the running one to the map, with the
  // match's rules on the map's own line, so they hold from its start.
  {
    cl::DedicatedHost only = h;
    only.only = true;
    ge::console::Console con2(false);
    con2.add_command("connect", "connect", [](ge::console::Console&, const ge::console::Args&) {});
    cl::add_dedicated_commands(con2, only);
    con2.execute("hostdedicated dm2 g_gametype 4");
    CHECK(printed(con2, "changes to dm2"));
    std::ifstream f(ge::server::hosted_commands_path(h.state, 27942));
    std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    CHECK_MSG(all.ends_with("map dm2 g_gametype \"4\"\n"), all);
  }
  // A single-player arena is a new game: the running server is stopped and a fresh one started
  // on the arena with its rules, never told to change (its bots, its program, its map before).
  {
    cl::DedicatedHost only = h;
    only.only = true;
    ge::console::Console con3(false);
    std::string joined3;
    con3.add_command("connect", "connect",
                     [&](ge::console::Console&, const ge::console::Args& a) { joined3 = a[1]; });
    cl::add_dedicated_commands(con3, only);
    con3.execute("hostspmap q3dm0 g_gametype 2");
    CHECK_MSG(printed(con3, "Started your server on port 27942"),
              con3.output().empty() ? "" : con3.output().back());
    CHECK(joined3 == "127.0.0.1:27942");
    CHECK(!ge::server::process_alive(found[0].pid));
    const std::vector<ge::server::Hosted> now = ge::server::hosted_list(h.state);
    CHECK(now.size() == 1 && now[0].pid != found[0].pid && ge::server::hosted_alive(now[0]));
    found[0] = now[0];
  }
  con.execute("stopdedicated");
  CHECK(printed(con, "Stopped your server on port 27942."));
  CHECK(!ge::server::process_alive(found[0].pid));
  CHECK(ge::server::hosted_list(h.state).empty());
  ge::test::clear_dir(root);
}

// The window's classic remix is its server's too: written in the cfg as the match starts (a rule
// asked for wins), and a cr_ setting changed while it runs sent to its console, alone.
TEST(the_windows_remix_goes_to_the_server_it_starts_and_follows_its_changes) {
  const fs::path root = fs::temp_directory_path() / "ge_se_host_remix";
  ge::test::clear_dir(root);
  fs::create_directories(root);
  const fs::path program = root / "sesv";
  std::ofstream(program) << "#!/bin/sh\nexec sleep 600\n";
  fs::permissions(program, fs::perms::owner_all);
  cl::DedicatedHost h{program.string(),
                      root.string(),
                      (root / "cli").string(),
                      (root / "logs").string(),
                      "",
                      27962};
  std::vector<std::pair<std::string, std::string>> remix = {
      {"cr_enabled", "0"}, {"cr_physics", "q2"}, {"cr_items", "q2"}};
  h.remix = [&] { return remix; };
  ge::console::Console con(false);
  con.add_command("connect", "connect", [](ge::console::Console&, const ge::console::Args&) {});
  cl::add_dedicated_commands(con, h);
  const auto read = [](const fs::path& at) {
    std::ifstream f(at);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  const std::string cfg = (fs::path(h.state) / "server-27962.cfg").string();
  const std::string typed = ge::server::hosted_commands_path(h.state, 27962);
  con.execute("hostdedicated dm4 fraglimit 20");
  CHECK_MSG(read(cfg) == "set fraglimit \"20\"\n", read(cfg));  // off: nothing of it is said
  CHECK(cl::window_servers_run());
  CHECK(cl::window_servers_told(remix) == 0);
  remix[0].second = "1";  // turned on during the match
  CHECK(cl::window_servers_told(remix) == 1);
  CHECK_MSG(read(typed) == "set cr_enabled \"1\"\n", read(typed));
  con.execute("stopdedicated");
  con.execute("hostdedicated dm4 cr_items q3");
  CHECK_MSG(read(cfg) == "set cr_enabled \"1\"\nset cr_physics \"q2\"\nset cr_items \"q3\"\n",
            read(cfg));
  con.execute("stopdedicated");
  ge::test::clear_dir(root);
}
#endif

// The window's commands read the game loaded when they run: a game switched to in the window
// (Quake III after Quake) starts its own single-player arenas, which Quake has none of.
TEST(the_window_s_commands_follow_the_game_switched_to) {
  ge::console::Console con;
  const std::string root = "/games/install";
  const shooters_edge::profiles::GameProfile* game = &shooters_edge::profiles::game_or_home("q1");
  cl::add_window_dedicated(con, "/prefs-nowhere", &root, &game, nullptr);
  CHECK(con.has_command("hostspmap"));
  con.execute("hostspmap q3dm1");
  CHECK(printed(con, "no single-player arenas"));
  game = &shooters_edge::profiles::game_or_home("q3");
  con.execute("hostspmap q3dm1");
  CHECK(printed(con, "server is not installed beside the game"));
}

// A match asked for on the command line, before the window can host, waits until it can: kept as
// typed and run in order; a window that never hosts says the word is unknown.
TEST(the_command_line_s_match_waits_until_the_window_hosts) {
  const std::string root = "/games/install";
  const shooters_edge::profiles::GameProfile* game = &shooters_edge::profiles::game_or_home("q1");
  ge::console::Console con;
  cl::HeldHosts held;
  cl::hold_host_words(con, held);
  con.execute("hostspmap q3dm1 g_gametype 2");
  con.execute("hostdedicated dm4 sv_hostname \"two words\"");
  CHECK(!printed(con, "unknown command"));
  CHECK(held.lines.size() == 2 && held.lines[1] == "hostdedicated dm4 sv_hostname \"two words\"");
  cl::add_window_dedicated(con, "/prefs-nowhere", &root, &game, nullptr);
  CHECK(cl::run_held_hosts(con, held));
  CHECK(printed(con, "no single-player arenas"));  // Quake's answer: the real word ran
  CHECK(!cl::run_held_hosts(con, held));           // once

  ge::console::Console none;
  cl::hold_host_words(none, held);
  none.execute("hostspmap q3dm1");
  cl::add_window_dedicated(none, "", &root, &game, nullptr);
  CHECK(cl::run_held_hosts(none, held));
  CHECK(printed(none, "unknown command 'hostspmap'"));
}

// A port another program holds is passed over for the next free one, never a refusal.
TEST(a_taken_port_is_passed_over_for_the_next_free_one) {
  ge::net::Transport held;
  int at = 0;
  for (int p = 27947; p < 27990 && at == 0; p++)  // a port this test can hold
    if (cl::free_port(p, "", 1) == p && cl::free_port(p + 1, "", 1) == p + 1 &&
        ge::net::open_udp_transport(held, ge::net::ipv4(0, 0, 0, 0, static_cast<uint16_t>(p)),
                                    nullptr))
      at = p;
  CHECK(at != 0);
  CHECK_MSG(cl::free_port(at) == at + 1, std::to_string(cl::free_port(at)));
  CHECK(cl::free_port(at, "", 1) == 0);  // no other port tried: none free
  ge::net::close_transport(held);
  CHECK(cl::free_port(at) == at);  // closed, it is free again
}

#ifndef _WIN32
// The window's servers take the loaded game's own port, and switching games stops the one the
// window started (stop_window_servers, as client/window/main_calls.cpp runs it), so the next game
// finds its port free: Quake's server on 27500 is gone before Quake III Arena starts on 27960.
TEST(switching_games_stops_the_server_the_window_started) {
  const fs::path root = fs::temp_directory_path() / "ge_se_host_switch";
  ge::test::clear_dir(root);
  fs::create_directories(root);
  const fs::path program = root / "sesv";
  std::ofstream(program) << "#!/bin/sh\necho \"serving $*\"\nexec sleep 600\n";
  fs::permissions(program, fs::perms::owner_all);
  const std::string install = root.string();
  const shooters_edge::profiles::GameProfile* game = &shooters_edge::profiles::game_or_home("q1");
  ge::console::Console con(false);
  std::string joined;
  con.add_command("connect", "connect",
                  [&](ge::console::Console&, const ge::console::Args& a) { joined = a[1]; });
  // The window's wiring (add_window_dedicated) with this test's stand-in program and folders.
  cl::DedicatedHost h;
  h.program = program.string();
  h.root = install;
  h.state = (root / "cli").string();
  h.logs = (root / "logs").string();
  h.game_port = [](std::string_view id) {  // a test's own ports, one per game
    return id == "q1" ? 27951 : id == "q2" ? 27952 : 27953;
  };
  h.now = [&](cl::DedicatedHost& d) { d.game_id = std::string(game->id); };
  cl::add_dedicated_commands(con, h);
  con.execute("hostdedicated dm4");
  CHECK_MSG(printed(con, "Started your server on port 27951"),
            con.output().empty() ? "" : con.output().back());
  CHECK(joined == "127.0.0.1:27951");
  std::vector<ge::server::Hosted> found = ge::server::hosted_list(h.state);
  CHECK(found.size() == 1 && ge::server::hosted_alive(found[0]));
  // The game switched: what the window started is stopped, its record gone.
  game = &shooters_edge::profiles::game_or_home("q2");
  CHECK(cl::stop_window_servers());
  CHECK(found.empty() || !ge::server::process_alive(found[0].pid));
  CHECK(ge::server::hosted_list(h.state).empty());
  CHECK(!cl::stop_window_servers());  // nothing left to stop
  // The next game's server takes that game's own port.
  con.execute("hostdedicated q2dm1");
  CHECK_MSG(printed(con, "Started your server on port 27952"),
            con.output().empty() ? "" : con.output().back());
  CHECK(joined == "127.0.0.1:27952");
  // A server the window did not start (the CLI's, another window's) is never its to stop.
  found = ge::server::hosted_list(h.state);
  CHECK(found.size() == 1);
  CHECK(cl::stop_window_servers());
  ge::server::Hosted other;
  std::string why;
  cl::DedicatedHost cli = h;
  cli.port = 27954;
  CHECK(ge::server::spawn_server(cl::dedicated_ask(cli, "dm6", {}), other, why));
  CHECK(!cl::stop_window_servers());
  CHECK(ge::server::hosted_alive(other));
  CHECK(ge::server::stop_hosted(h.state, other, why));
  ge::test::clear_dir(root);
}
#endif
