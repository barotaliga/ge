// THE SCOREBOARD of a multiplayer match of Return to Castle Wolfenstein: the goals with who holds
// each, the time left and the next wave, and the two sides' players, best first, with the watchers
// below them. Once the match is over the winner's flags and portrait stand in the goals' place.
//
// ge:summary Return to Castle Wolfenstein's multiplayer scoreboard: goals, sides, watchers, the end
// ge:keywords rtcw multiplayer scoreboard rtcw_match_board side-panel goals intermission winner
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#pragma once

#include "shooters_edge/rtcw/hud/rtcw_match_hud.hpp"

namespace shooters_edge::hud {

// How solid the board stands: 1 while asked for or the match is over, then fading.
float rtcw_match_board_solid(const RtcwHudInput& in);

void rtcw_match_board(const RtcwHudInput& in, float solid, RtcwHudOps& out);

}  // namespace shooters_edge::hud
