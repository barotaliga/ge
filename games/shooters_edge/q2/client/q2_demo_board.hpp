// THE SCOREBOARD A QUAKE II SERVER SENDS, read back: its layout text has a row a player, the only
// place its game tells everyone's score (q2_demo_board.cpp, q2_metadata.cpp).
//
// ge:summary The rows of the scoreboard layout a Quake II server sends: slot, score, ping, minutes
// ge:keywords q2 scoreboard layout client-row ctf-row board-rows score ping minutes
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_board_test.cpp
#pragma once

#include <string_view>
#include <vector>

namespace shooters_edge::client {

struct Q2BoardRow {
  int slot = 0, score = 0, ping = 0;
  int minutes = -1;  // -1: a team board's row, which tells none
};

// The rows of `layout`; false when it is no scoreboard.
bool q2_board_rows(std::string_view layout, std::vector<Q2BoardRow>& out);

}  // namespace shooters_edge::client
