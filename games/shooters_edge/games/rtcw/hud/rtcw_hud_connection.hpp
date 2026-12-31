// A JOINED MATCH'S CONNECTION, shown: the graph every game on this technology shares
// (gen3/lag_graph.hpp), 48 units square at the right edge above the match's own things, and the
// words and the plug once the server stopped answering. The plug has a place of its own, below
// the graph, so that it shows with the graph off.
//
// ge:summary Return to Castle Wolfenstein's connection graph and interrupted notice, as HUD draws
// ge:keywords rtcw lag-graph cg_lagometer connection-interrupted net-plug rtcw_hud_connection
// ge:skill ui net
// ge:test tests/rtcw_hud_connection_test.cpp
#pragma once

#include "gen3/lag_graph.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace shooters_edge::hud {

void rtcw_hud_connection(const ge::gen3::LagMemory& kept, const ge::gen3::LagShown& shown,
                         RtcwHudOps& out);

}  // namespace shooters_edge::hud
