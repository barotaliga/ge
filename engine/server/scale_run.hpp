// SERVERS THAT START AS THEY ARE NEEDED (`--scale`, docs/servers.md): one process that holds each
// game's range of ports (scale_front.hpp), starts the servers behind it as processes of their own
// (this same program, told where its front is by the environment), measures what they use
// (scale_measure.hpp), and starts and ends them by the rules (scale_policy.hpp) within the limits
// of scaling.cfg (scale_config.hpp).
//
//   sesv --scale --root=/games          every game of scaling.cfg; other flags go to each server
//
// WHAT GOES WRONG STAYS SMALL: a server that crashes takes its own players with it and is started
// again; one that does not start is tried again after longer and longer waits, its log's last line
// said; and when this process ends, killed or not, its servers end with it (keeper.hpp, and the
// front link's silence on a machine that has no keeper).
//
// ITS CONSOLE (the terminal, and `--commands=FILE`): `status`; `tell GAME[#N] LINE` runs a line on
// a game's servers; `drain` starts nothing more, ends each server as it empties and then ends, for
// an update nobody is thrown out by; `quit` ends everything now, every player told.
//
// THE STATE, for other programs (a player's CLI, a status page): `scaling-state.json` beside
// scaling.cfg, written again every few seconds: the limits and what is used, and for each game its
// ports, the empty one on show, why no more are started, and each server's people, seats, map,
// processor and memory.
//
// ge:summary --scale: one process that holds every game's port and runs the servers behind it
// ge:keywords server scaling scale_main supervisor on-demand dynamic-hosting child-process status
// ge:keywords drain scaling-state port-range sesv
// ge:skill net
// ge:test tests/server_scale_run_test.cpp
#pragma once

#include <string>
#include <vector>

#include "server/server.hpp"

namespace ge::server {

// The process from its command line to its end; `file` is scaling.cfg's path ("": the servers
// folder's). The exit code.
int scale_main(const std::vector<std::string>& args, const std::string& file,
               const ServerGame& game);

// The state file's path for the scaling.cfg at `cfg`.
std::string scale_state_path(const std::string& cfg);

}  // namespace ge::server
