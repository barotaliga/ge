// Quake III Arena's scoreboard for the hub (client/hud/hub_board.hpp): the board of the scores key
// as a watcher sees it (games/q3/hud/q3_scoreboard.hpp), laid out from a server's record: who leads
// in a team game, the column heads, each team's lines under a band of its colour, the watchers
// last. No line is left out however many play. A record names no models, so the heads are left out,
// and the minutes where nobody's are told.
//
// ge:summary Quake III Arena's scoreboard laid out for the hub from a server's record
// ge:keywords q3 hub scoreboard board-sheet hub_board column-heads team-bands
// ge:skill net ui
// ge:test tests/shooters_edge_q3_hub_board_test.cpp
#pragma once

#include "shooters_edge/client/hud/hub_board.hpp"

namespace shooters_edge::client {

extern const HubBoard kQ3HubBoard;

}  // namespace shooters_edge::client
