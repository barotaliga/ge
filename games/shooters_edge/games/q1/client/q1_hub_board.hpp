// Quake's scoreboard for the hub (client/hud/hub_board.hpp): the board of the scores key drawn from
// a server's record, the teams' over it in a team game. The record tells no loss, so `pl` is left
// out, and `time` too when nobody's minutes are told.
//
// ge:summary Quake's and QuakeWorld's scoreboard laid out for the hub from a server's record
// ge:keywords q1 qw hub scoreboard board-sheet hub_board ranking
// ge:skill net ui
// ge:test tests/shooters_edge_q1_hub_board_test.cpp
#pragma once

#include "shooters_edge/client/hud/hub_board.hpp"

namespace shooters_edge::client {

extern const HubBoard kQ1HubBoard;

}  // namespace shooters_edge::client
