// Return to Castle Wolfenstein's noises of a move (games/rtcw/defs/rtcw_move_noise.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's noises of a move
// ge:keywords test rtcw noise footstep hard-landing sneak
// ge:skill testing shooter
#include "shooters_edge/games/rtcw/defs/rtcw_move_noise.hpp"

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace {

using namespace ge::classic;

RtcwPlayerState made(std::initializer_list<int32_t> events) {
  RtcwPlayerState ps;
  for (const int32_t e : events) ps.events[ps.event_sequence++ % kRtcwMaxEvents] = e;
  return ps;
}
constexpr int32_t kStep = 1, kCarpetStep = 8, kSplash = 9, kShortDrop = 16, kHurt = 20;

TEST(steps_are_heard_unless_the_body_sneaks) {
  RtcwPlayerState ps = made({kStep, kSplash, kCarpetStep});
  CHECK(rtcw_move_noises(ps, 0, 0) == 2);
  CHECK(rtcw_move_noises(ps, 1, 0) == 1);
  CHECK(rtcw_move_noises(ps, 3, 0) == 0);
  CHECK(rtcw_move_noises(ps, 0, kRtcwButtonWalking) == 0);
  ps.move_flags |= kRtcwFlagDucked;
  CHECK(rtcw_move_noises(ps, 0, 0) == 0);
}

TEST(a_hard_landing_is_heard_however_the_body_moves) {
  RtcwPlayerState ps = made({kShortDrop, kHurt});
  ps.move_flags |= kRtcwFlagDucked;
  CHECK(rtcw_move_noises(ps, 0, kRtcwButtonWalking) == 1);
}

TEST(events_the_state_no_longer_holds_are_not_counted) {
  const RtcwPlayerState ps = made({kStep, kStep, kStep, kStep, kStep, kStep});
  CHECK(rtcw_move_noises(ps, 0, 0) == kRtcwMaxEvents);
}

}  // namespace
