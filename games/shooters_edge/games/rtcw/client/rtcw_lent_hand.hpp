// THIS GAME'S WEAPON IN A PLAYER'S HAND UNDER ANOTHER GAME'S RULES (`cr_items rtcw`): what those
// rules say of it (`RtcwLentSays`: its shots, how far it is put away, how the
// player moves) as this game's own first-person weapon reads it (rtcw_held.hpp), so that its hands
// play their clips, its flash shows and it swings with the step as it does at home.
//
//   RtcwLentHand hand;                                       // kept with the things
//   const RtcwHeldTold told = hand.step(says, feet, fov, now_ms);    // each frame
//
// - **A weapon taken in hand** is raised by its clip, unless it fires at once or was there from
//   the start.
// - **The trigger** is known by its shots: held while the last is no older than the weapon's own
//   time to the next.
// - **The step** counts on while the player walks, at a run's pace, and a fall that ends dips it.
//
// ge:summary Another game's word of a lent weapon told as this game's held weapon, clips and all
// ge:keywords rtcw classic-remix cr_items rtcwlenthand lent-hand held-weapon hands-clips raise
// ge:keywords view-weapon stride landing
// ge:skill render classic
// ge:test tests/rtcw_lent_hand_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>

#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"

namespace shooters_edge::client {

// A frame of what the rules say of the hand (client/effects/world_fx.hpp's LentHand, its weapon
// known).
struct RtcwLentSays {
  int32_t weapon = 0;    // the campaign's number; 0 none of this game's
  bool shown = false;    // in the player's eyes at all
  float lowered = 0;     // how far put away, 0 up .. 1 out of view,
  bool raising = false;  // and whether it is on its way up
  int32_t shot_ms = -1;  // since its last shot (-1: none yet)
  int32_t shot = 0;      // that shot's number
  float velocity[3] = {0, 0, 0};
  bool on_ground = true;
};

class RtcwLentHand {
 public:
  // `feet`: the player's place (where his light is read). `fov`: the view's width in degrees, as
  // a 4:3 screen would have it.
  RtcwHeldTold step(const RtcwLentSays& lent, const float (&feet)[3], float fov, int32_t now_ms);

 private:
  int32_t clip_of(const RtcwLentSays& lent, int32_t now_ms);
  void walk(const RtcwLentSays& lent, int32_t now_ms);

  int32_t now_ms_ = -1;
  int32_t weapon_ = 0, taken_ms_ = 0;
  bool raised_ = false;  // by its clip, since `taken_ms_`
  int32_t clip_ = 0;     // with the bit that turns over as one starts again
  int32_t shot_ = 0;     // the number of the last seen
  float stride_ = 0;     // of 256: two steps
  bool grounded_ = true;
  float fall_ = 0;  // units a second, as last seen in the air
  float dip_ = 0;
  int32_t landed_ms_ = 0;
};

}  // namespace shooters_edge::client
