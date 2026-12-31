// THE BOARD AT A LEVEL'S EXIT: how long it took, the objectives met, the secret places and the
// treasure found, and the attempts, shown while the player looks at the way out, and whether the
// way is open. It comes up over a quarter of a second and leaves as a hint does.
//
// The server tells the numbers as one text (server/rtcw_campaign.hpp: `rtcw_mission_stats`):
// `s=,hours,minutes,seconds,met,needed,secrets,of,treasure,of,attempts`.
//
// ge:summary Return to Castle Wolfenstein's board of a level's numbers at its exit
// ge:keywords rtcw hud exit-board exit-stats mission-stats objectives secrets treasure attempts
// ge:keywords rtcw_hud_exit rtcw_exit_numbers
// ge:skill ui shooter
// ge:test tests/rtcw_hud_exit_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace shooters_edge::hud {

struct RtcwExitNumbers {
  // A count and what it is out of.
  struct Share {
    int32_t have = 0, all = 0;
  };
  std::array<int32_t, 3> clock{};  // hours, minutes, seconds
  Share objectives, secrets, treasure;
  int32_t attempts = 0;
};

// False when the text does not hold them all.
bool rtcw_exit_numbers(std::string_view text, RtcwExitNumbers& out);

// Nothing while no exit was looked at of late, a menu is up or the numbers are not told.
void rtcw_hud_exit(const RtcwHudInput& in, RtcwHudOps& out);

}  // namespace shooters_edge::hud
