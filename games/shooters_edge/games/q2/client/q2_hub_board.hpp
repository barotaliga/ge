// Quake II's scoreboard for the hub (client/hud/hub_board.hpp): the layout program its server sends
// for the scores key (games/q2/hud/q2_score_blocks.hpp), written from a server's record and run by
// the status bar's language. Everybody on a side: capture the flag's two columns; else the blocks
// in two columns, taller than a screen's six when more than twelve play. The record names no skins,
// so each block has the icon a client shows for one it lacks, and no `Time:` line where nobody's
// minutes are told.
//
// ge:summary Quake II's score blocks and its capture-the-flag board for the hub
// ge:keywords q2 hub scoreboard board-sheet hub_board score-blocks ctf-board
// ge:skill net ui
// ge:test tests/shooters_edge_q2_hub_board_test.cpp
#pragma once

#include "shooters_edge/client/hud/hub_board.hpp"

namespace shooters_edge::client {

extern const HubBoard kQ2HubBoard;

}  // namespace shooters_edge::client
