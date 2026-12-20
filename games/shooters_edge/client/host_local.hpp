// THE WINDOW'S OWN SERVER FOR A GAME WHOSE MATCHES ARE ITS SERVER'S (profiles::GameProfile's
// `module_rules`, Quake III Arena): the game's dedicated server run inside the window
// (engine/server/hosted.hpp), stepped from the window's frame, the window's client joining it on
// 127.0.0.1 as any client would. It lives while the window's game does: switching games or
// quitting the window ends it (host_dedicated.hpp's `stop_window_servers`), its socket closed. One
// per process: a new match on another map or rules starts it again.
//
// What it prints goes to the window's console, a line each.
//
// ge:summary The window's own in-process server for a game whose matches are its server's
// ge:keywords host-local hosted-run local-server in-window listen module-rules quake3 loopback
// ge:skill net
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "server/hosted.hpp"
#include "server/spawn.hpp"

namespace shooters_edge::client {

struct LocalServer {
  ge::server::HostedRun run;
  int port = 0;
  bool loopback = false;  // a single-player arena's: on 127.0.0.1 alone, never a match others join
  std::vector<std::pair<std::string, bool>> lines;  // printed since the last frame (error or not)
};

// The window's one.
LocalServer& local_server();

// The server for `ask` (its port, map, name, password, bots, mods, its cfg lines and extra flags;
// no program, state or logs: nothing is written for another process) opened for `game` in place of
// one running; false with the reason.
bool local_start(LocalServer& s, const ge::server::SpawnAsk& ask,
                 const ge::server::ServerGame& game, std::string& error);

// Whether it runs.
bool local_running(const LocalServer& s);

// Whether `address` ("host:port", as a join names it) is this window's own running server.
bool local_is(const LocalServer& s, const std::string& address);

// Its frames due by now, and the lines it printed said on `con`; an ended run closed and said.
void local_frame(LocalServer& s, ge::console::Console& con);

// Ended as the dedicated server ends (its recordings written); nothing when none runs.
void local_stop(LocalServer& s);

}  // namespace shooters_edge::client
