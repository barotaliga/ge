// ANOTHER GAME'S WEAPON IN QUAKE III ARENA'S HANDS: the frame its own view model shows, stepped by
// its own game's hand. Quake III Arena's rules keep the shots and the switch (their clock brings
// each weapon's own times, `Q3WornClock`); the picture is told of them, and the hand answers as it
// does at home:
//
//   Q3WornHand hand;                                    // kept by the drawer
//   const Q3WornHandFrame at = q3_worn_hand_step(hand, row, quake, in, n);  // once a drawn frame
//
// - **Quake II's** (q2/defs/q2_hand.hpp): a tenth a step, drawn between its frames; raised when
//   taken up, going round its idle run with its rests, firing by its own runs (the chaingun's spin
//   up and down, the hyperblaster's loop), put away when lowered.
// - **Quake's** (`q1_view_frame`, q1/defs/q1_arms.hpp): the first frame, and the fire run a shot
//   starts; the nailguns and the lightning gun go round theirs while they fire.
// - **Any other's**: the first frame, and every other one in turn, ten a second, from a shot.
//
// A weapon first seen (a map begun, another player followed, a clock that jumped) is at rest.
//
// ge:summary The frame another game's held weapon shows in Quake III Arena, by its own game's hand
// ge:keywords q3-worn-hand q3_worn_hand_step view-model hand-frame remix cr_items one-path raise
// ge:skill classic shooter
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_hand.hpp"
#endif

namespace shooters_edge::client {

struct Q3WornHandIn {
  int32_t weapon = 0;  // the slot it is held in
  int32_t now_ms = 0;
  int32_t flash_ms = -1;   // ms since its last shot, -1 none known
  int32_t shot_stamp = 0;  // the shot's own stamp, 0 none known
  bool firing = false;     // the trigger is held
  bool lowering = false;   // going down for another weapon
  uint32_t who = 0;        // the player, for the idle run's rests
};

struct Q3WornHandFrame {
  int before = 0, frame = 0;
  float back = 0;  // the share of `before` still shown
};

struct Q3WornHand {
  int32_t weapon = 0;  // 0: nothing held yet
  int32_t seen_ms = 0;
  int32_t step_ms = 0;  // when the last tenth was stepped
  int32_t shot_ms = 0;  // the last shot's own time or stamp
  bool shot_known = false;
  int32_t run_ms = 0;  // when the fire run began
  bool running = false;
  int before = 0;  // the frame shown a step ago
#if SE_BUILT_Q2
  ge::classic::Q2Hand q2{};
#endif
};

// The hand moved on to `in.now_ms`, and what a view model of `frames` frames shows then.
Q3WornHandFrame q3_worn_hand_step(Q3WornHand& hand, const profiles::WeaponRow& row, bool quake,
                                  const Q3WornHandIn& in, int frames);

}  // namespace shooters_edge::client
