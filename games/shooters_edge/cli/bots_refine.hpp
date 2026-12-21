// `secli bots refine`: the server's way of growing its bots' where head (docs/goals/M82.md § M82o)
// run by hand over recordings, folders of them or their web addresses, so a store of matches
// played elsewhere teaches the same head `sv_botnets` grows on a server. Each recording is read
// into the where head's rows (net_refine.hpp: every player each second, multiview recordings
// above all), added to the folder's store, and the head trained on the older rows, kept only
// when it does better on the newest. The folder is the one a server keeps (`nets/` in its game
// folder), so a head grown here is the one sebot plays with beside that server.
//
// ge:summary secli bots refine: recordings, folders or URLs refine the where head as sv_botnets does
// ge:keywords secli bots-refine where-head nets-folder refine_where server-learns m82o m82p urls
// ge:skill agent-interface shooterbots
// ge:test tests/shooters_edge_net_refine_test.cpp
#pragma once

#include <vector>

#include "gamecli/gamecli.hpp"

namespace shooters_edge::cli {

std::vector<ge::gamecli::Command> bots_refine_commands();
std::vector<ge::gamecli::CommandFlags> bots_refine_flags();

}  // namespace shooters_edge::cli
