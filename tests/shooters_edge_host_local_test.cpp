// The window's own in-process server (games/shooters_edge/client/listen/host_local.hpp): a server
// ask opened in the window with no program, record or log of its own, its cfg lines and name taken,
// its lines said on the window's console, stepped by the window's frames, and stopped.
//
// ge:summary Tests the window's own in-process server: start from an ask, frames, lines, stop
// ge:keywords test host-local local_start local_frame local_stop hosted-run in-window
// ge:skill net testing
#include <filesystem>
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "server/sample.hpp"
#include "server/spawn.hpp"
#include "shooters_edge/client/listen/host_local.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;

namespace {

bool printed(const ge::console::Console& con, const std::string& text) {
  for (const std::string& line : con.output())
    if (line.find(text) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(the_windows_own_server_opens_from_an_ask_says_its_lines_and_stops) {
  const fs::path root = fs::temp_directory_path() / "ge_host_local";
  fs::remove_all(root);
  fs::create_directories(root / "base");
  ge::server::SpawnAsk ask;
  ask.program = "/no/such/sesv";  // not started: the server runs in this process
  ask.root = root.string();
  ask.state = (root / "state").string();
  ask.port = 27931;
  ask.name = "Window Arena";
  ask.cfg = "set sv_maxclients \"5\"\n";
  ask.extra = {"--offline"};
  cl::LocalServer s;
  std::string error;
  CHECK_MSG(cl::local_start(s, ask, ge::server::sample_game(), error), error);
  CHECK(cl::local_running(s) && s.port == 27931);
  CHECK(s.run.server() != nullptr);
  // Nothing written for another process: no record or cfg in the state folder.
  CHECK(!fs::exists(ask.state));
  ge::console::Console con(false);
  cl::local_frame(s, con);
  CHECK(printed(con, "Window Arena"));  // its banner, on the window's console
  CHECK(s.lines.empty());
  CHECK(s.run.server()->frame >= 1);
  // The cfg's set reached the server's console.
  CHECK(s.run.server()->config.maxclients == 5);
  // Nobody is held to a command a second in a player's own window.
  CHECK(s.run.server()->config.created.at("sv_floodprotect") == "0");
  cl::local_stop(s);
  CHECK(!cl::local_running(s) && s.port == 0);
  cl::local_stop(s);  // nothing when none runs
  fs::remove_all(root);
}

TEST(the_windows_own_server_ending_by_itself_is_said_and_closed) {
  const fs::path root = fs::temp_directory_path() / "ge_host_local_quit";
  fs::remove_all(root);
  fs::create_directories(root / "base");
  ge::server::SpawnAsk ask;
  ask.root = root.string();
  ask.port = 27932;
  ask.extra = {"--offline"};
  cl::LocalServer s;
  std::string error;
  CHECK_MSG(cl::local_start(s, ask, ge::server::sample_game(), error), error);
  ge::console::Console con(false);
  s.run.console("quit");
  cl::local_frame(s, con);
  CHECK(!cl::local_running(s) && s.port == 0);
  CHECK(printed(con, "Your game's server has ended."));
  fs::remove_all(root);
}

TEST(the_administrators_words_reach_the_windows_own_server_and_no_other) {
  const fs::path root = fs::temp_directory_path() / "ge_host_local_admin";
  fs::remove_all(root);
  fs::create_directories(root / "base");
  ge::server::SpawnAsk ask;
  ask.root = root.string();
  ask.port = 27933;
  ask.extra = {"--offline"};
  cl::LocalServer s;
  std::string error;
  CHECK_MSG(cl::local_start(s, ask, ge::server::sample_game(), error), error);
  ge::console::Console con(false);
  con.add_command("status", "status: as before",
                  [](ge::console::Console& c, const ge::console::Args&) { c.print("before"); });
  std::string joined;
  cl::add_local_admin(con, s, [&joined] { return joined; });
  con.run_now("status");  // on no server: the word it stood over
  CHECK(printed(con, "before"));
  joined = "10.0.0.1:27933";
  con.run_now("kick someone");  // another's server: never this one's console
  CHECK(printed(con, "kick: you are not hosting a match."));
  joined = "127.0.0.1:27933";
  con.run_now("sv echo from-the-window");
  cl::local_frame(s, con);
  CHECK(printed(con, "from-the-window"));
  // What players say to each other is not repeated on the host's console: it hears its own.
  s.lines.emplace_back("(Red\x19): the other side's plan", false);
  cl::local_frame(s, con);
  CHECK(!printed(con, "the other side's plan"));
  CHECK(s.lines.empty());
  // Left running: the server closes with `s`, its last lines said to nobody.
  fs::remove_all(root);
}
