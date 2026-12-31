// The hand on another game's weapon (rtcw_worn_hand.hpp).
//
// ge:summary A frame's word of the held weapon turned into the shared hand's, and back to frames
// ge:keywords rtcw classic-remix worn-hand view-model lowering shot-stamp
// ge:skill classic shooter
// ge:test tests/rtcw_worn_hand_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_worn_hand.hpp"

namespace shooters_edge::client {

ge::morph::FramePair rtcw_worn_hand_frames(const WornArm& arm, const RtcwHeldTold& told,
                                           int32_t now_ms, int frames, WornHand& hand,
                                           bool between) {
  const WornHandFrame at =
      worn_hand_step(hand, arm,
                     {.weapon = told.weapon,
                      .now_ms = now_ms,
                      .flash_ms = told.shot_at_ms > 0 ? now_ms - told.shot_at_ms : -1,
                      .shot_stamp = told.shot_at_ms,
                      .firing = told.firing,
                      .lowering = !told.raising && told.change_for_ms > 0},
                     frames);
  if (!between) return {.from = at.frame, .to = at.frame, .part = 0};
  return {.from = at.before, .to = at.frame, .part = 1.0f - at.back};
}

}  // namespace shooters_edge::client
