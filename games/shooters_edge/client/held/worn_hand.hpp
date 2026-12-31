// ANOTHER GAME'S WEAPON IN A GAME'S HANDS: the frame its own view model shows, stepped by its own
// game's hand. The rules played keep the shots and the switch (their clock brings each weapon's own
// times); the picture is told of them, and the hand answers as it does at home. For every window
// that draws a weapon its rules only wear:
//
//   WornHand hand;                                              // kept by the drawer
//   const WornHandFrame at = worn_hand_step(hand, arm, in, n);  // once a drawn frame
//
// - **Quake II's** (games/q2/defs/q2_hand.hpp): a tenth a step, drawn between its frames; raised
// when
//   taken up, going round its idle run with its rests, firing by its own runs (the chaingun's spin
//   up and down, the hyperblaster's loop), put away when lowered.
// - **Quake's** (`q1_view_frame`, games/q1/defs/q1_arms.hpp): the first frame, and the fire run a
// shot
//   starts; the nailguns and the lightning gun go round theirs while they fire.
// - **Any other's**: the first frame, and every other one in turn, ten a second, from a shot;
//   round them while the trigger is held for one that `runs_on`.
//
// A weapon first seen (a map begun, another player followed, a clock that jumped) is at rest.
//
// ge:summary The frame another game's held weapon shows in any window, by its own game's hand
// ge:keywords worn-hand worn_hand_step view-model hand-frame remix cr_items one-path raise
// ge:skill classic shooter
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hand.hpp"
#endif

namespace shooters_edge::client {

// Which weapon it is.
struct WornArm {
  std::string_view game;  // "q1", "q2"; any other has no hand of its own here
  int id = 0;             // that game's own number for it (gc::Q1ArmId, gc::Q2ArmId)
  bool runs_on = false;   // any other's: its shots run into one another while the trigger is held
};

struct WornHandIn {
  int32_t weapon = 0;  // the played game's number for it, never 0: a new one is another weapon
  int32_t now_ms = 0;
  int32_t flash_ms = -1;   // ms since its last shot, -1 none known
  int32_t shot_stamp = 0;  // the shot's own stamp, 0 none known
  bool firing = false;     // the trigger is held
  bool lowering = false;   // going down for another weapon
  uint32_t who = 0;        // the player, for the idle run's rests
};

struct WornHandFrame {
  int before = 0, frame = 0;
  float back = 0;  // the share of `before` still shown
};

struct WornHand {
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
WornHandFrame worn_hand_step(WornHand& hand, const WornArm& arm, const WornHandIn& in, int frames);

}  // namespace shooters_edge::client
