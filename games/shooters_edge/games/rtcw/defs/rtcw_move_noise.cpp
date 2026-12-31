// Return to Castle Wolfenstein's noises of a move (rtcw_move_noise.hpp).
//
// ge:summary Return to Castle Wolfenstein's noises of a move: counted from the move's events
// ge:keywords rtcw noise footstep hard-landing
// ge:skill shooter
// ge:test tests/rtcw_move_noise_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_move_noise.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/defs/rtcw_move_internal.hpp"

namespace ge::classic {

int32_t rtcw_move_noises(const RtcwPlayerState& ps, int32_t since, int32_t buttons) {
  using namespace detail::rtcw_move;
  const bool quiet = (ps.move_flags & kRtcwFlagDucked) != 0 || (buttons & kRtcwButtonWalking) != 0;
  int32_t noises = 0;
  for (int32_t n = std::max(since, ps.event_sequence - kRtcwMaxEvents); n < ps.event_sequence;
       ++n) {
    const int32_t event = ps.events[n & (kRtcwMaxEvents - 1)];
    const bool step = event >= kEvFootstep && event <= kEvFootstepCarpet;
    const bool hurt = event >= kEvFallDie && event <= kEvFallHurt50;
    noises += static_cast<int32_t>(hurt || (step && !quiet));
  }
  return noises;
}

}  // namespace ge::classic
