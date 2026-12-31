// THE HAND ON ANOTHER GAME'S WEAPON HERE: what a frame tells of the weapon in the watched player's
// hand (`RtcwHeldTold`), handed to the one hand every window holds a borrowed weapon in
// (client/held/worn_hand.hpp), and the frames its view model shows.
//
//   WornHand hand;  // kept by the drawer
//   piece.frames = rtcw_worn_hand_frames(look.hand, told, now_ms, frames, hand);
//
// ge:summary The view model frames of another game's weapon, by its own hand, from what is told
// ge:keywords rtcw classic-remix worn-hand rtcw_worn_hand_frames view-model one-path cr_items
// ge:skill classic shooter
// ge:test tests/rtcw_worn_hand_test.cpp
#pragma once

#include <cstdint>

#include "morph/bone_model.hpp"
#include "shooters_edge/client/held/worn_hand.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"

namespace shooters_edge::client {

// `arm` in the hand at `now_ms`, once a drawn frame; its view model has `frames` frames.
// `between`: drawn between its frames.
ge::morph::FramePair rtcw_worn_hand_frames(const WornArm& arm, const RtcwHeldTold& told,
                                           int32_t now_ms, int frames, WornHand& hand,
                                           bool between = true);

}  // namespace shooters_edge::client
