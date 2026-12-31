// Return to Castle Wolfenstein's scoreboard for the hub (client/hud/hub_board.hpp): the two sides'
// panels of the multiplayer scoreboard (`rtcw_match_board_afar`), laid out from a server's record,
// in the sheet of letters a match is written in. A side is the record's "axis" or "allies"; a
// server that tells nobody's side (the original's answer has none) has its players in one panel,
// best first, under no name, since two panels would look like the sides. A server that tells no
// side's score has the sides without it.
//
// ge:summary Return to Castle Wolfenstein's scoreboard laid out for the hub from a server's record
// ge:keywords rtcw hub scoreboard board-sheet hub_board side-panel axis allies hudchars
// ge:skill net ui
// ge:test tests/rtcw_hub_board_test.cpp
#pragma once

#include "shooters_edge/client/hud/hub_board.hpp"

namespace shooters_edge::client {

extern const HubBoard kRtcwHubBoard;

}  // namespace shooters_edge::client
