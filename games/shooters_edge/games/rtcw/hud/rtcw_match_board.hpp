// THE SCOREBOARD of a multiplayer match of Return to Castle Wolfenstein: the goals with who holds
// each, the time left and the next wave, and the two sides' players, best first, with the watchers
// below them. Once the match is over the winner's flags and portrait stand in the goals' place.
//
// `rtcw_match_board_afar` is the two sides' part of it for someone who is not in the match, as the
// hub shows it from a server's public record (client/rtcw_hub_board.hpp): no classes, since a
// player is told only his own side's, and every row, however many there are.
//
// ge:summary Return to Castle Wolfenstein's multiplayer scoreboard: goals, sides, watchers, the end
// ge:keywords rtcw multiplayer scoreboard rtcw_match_board side-panel goals intermission winner
// ge:keywords rtcw_match_board_afar from-afar whole-rows
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"

namespace shooters_edge::hud {

// How solid the board stands: 1 while asked for or the match is over, then fading.
float rtcw_match_board_solid(const RtcwHudInput& in);

void rtcw_match_board(const RtcwHudInput& in, float solid, RtcwHudOps& out);

// What is known of a match seen from afar.
struct RtcwBoardAfar {
  std::span<const RtcwScoreRow> rows;  // best first, `client` counting in `players`
  std::span<const RtcwMatchPlayerText> players;
  std::array<int32_t, 2> side_scores{};
  bool scored = true;  // the sides' scores are known
  bool sided = true;   // false: nobody's side is, and the rows fill both panels, unnamed
};
void rtcw_match_board_afar(const RtcwBoardAfar& a, RtcwHudOps& out);

}  // namespace shooters_edge::hud
