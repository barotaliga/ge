// `secli scale`, `scale init` and `scale check`: servers that start as people come (`sesv --scale`,
// docs/servers.md § Servers that start as they are needed), for the one who hosts them: the
// settings file written with its comments and nothing started, read and refused as the server's
// program would, and how the program that runs stands, read from the state it writes.
//
// ge:summary The player CLI's servers on demand: scaling.cfg written and checked, what runs now
// ge:keywords secli scale init check status scaling-cfg scaling-state on-demand hosting
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_scale_test.cpp
#pragma once

#include <vector>

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

std::vector<ge::gamecli::Command> scale_commands();

}  // namespace shooters_edge::cli
