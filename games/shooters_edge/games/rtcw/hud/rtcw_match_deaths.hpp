// HOW A DEATH IS TOLD in a multiplayer match of Return to Castle Wolfenstein: one line for
// everybody ("Anna was blasted by Bo's dynamite"), and for the one who killed a word in the middle
// of the screen. A blow from one's own side is told as that, whatever dealt it.
//
// ge:summary The line a Return to Castle Wolfenstein match tells of each death, by its cause
// ge:keywords rtcw multiplayer obituary death-line cause-of-death teammate-kill rtcw_match_death
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "shooters_edge/games/rtcw/hud/rtcw_match_told.hpp"

namespace shooters_edge::hud {

struct RtcwDeathTold {
  std::string line;    // for everybody
  std::string killer;  // for the one who did it; "" for no one
};

// `cause` in the multiplayer release's numbers; `by` no client: the world. `reader` looks on.
RtcwDeathTold rtcw_match_death(const RtcwMatchTexts& texts, int32_t dead, int32_t by, int32_t cause,
                               int32_t reader);

}  // namespace shooters_edge::hud
