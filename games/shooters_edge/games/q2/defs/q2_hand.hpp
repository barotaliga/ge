// QUAKE II'S HAND: the weapon held, raised, resting, fired and lowered again, one step a tenth of a
// second. There is this one hand: Quake II's own rules step it (`sq_hand_step`), and so does every
// game that borrows Quake II's weapons (`cr_items q2`): Quake's rules, and Quake III Arena's
// window, whose rules keep a clock of their own. The runs of frames and their arithmetic are
// q2_arms.hpp's.
//
//   const Q2HandTurn turn = q2_hand_turn(frames, pauses, hand, ask);
//   if (turn == Q2HandTurn::fires) q2_firing_step(...)   // the shots; `done`: ready again
//   if (turn == Q2HandTurn::lowered) q2_hand_take(hand)  // the next weapon, raised from frame 0
//
// - **Raising** climbs from frame 0 and is ready on the step after its last frame.
// - **Ready** goes round the idle run, resting on its pause frames; the press fires in the same
//   step. Asked for another weapon it lowers instead, the press left for the next one.
// - **Firing** is the caller's: whose shots, whose ammunition. No other weapon is taken up until
//   the fire run is over.
// - **Lowering** walks the put-away run and is `lowered` on the step after its last frame.
//
// ge:summary Quake II's hand, one for every game: raise, rest, fire and put away, a step a tenth
// ge:keywords q2-hand hand-step q2_hand_turn raise put-away lowering idle remix cr_items one-path
// ge:skill classic shooter
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_arms.hpp"

namespace ge::classic {

enum class Q2HandState : uint8_t { activating, ready, firing, dropping };

// What the hand is asked this step.
struct Q2HandAsk {
  bool attack = false;            // the trigger is down
  bool loaded = true;             // the ammunition for a shot is there
  bool lower = false;             // another weapon is wanted
  int swap = 1;                   // the frames a raise or a lowering goes on a step
  uint32_t draw = kQ2PauseRests;  // whether a pause frame holds (`q2_pause_draw`)
};

enum class Q2HandTurn : uint8_t {
  waits,    // nothing for the caller to do
  fires,    // the firing step is the caller's to make, on `frame`
  empty,    // the trigger is down with nothing to fire
  lowered,  // the weapon is away: the next one is taken up now
};

// The weapon just taken up: its raise from frame 0.
template <class Hand>
constexpr void q2_hand_take(Hand& h) {
  h.state = Q2HandState::activating;
  h.frame = 0;
  h.held_shots = 0;
}

// One step of `h` (its `state`, `frame` and `held_shots`) holding a weapon of runs `a`.
template <class Hand>
constexpr Q2HandTurn q2_hand_turn(const Q2ArmFrames& a, const Q2ArmPauses& p, Hand& h,
                                  const Q2HandAsk& ask) {
  switch (h.state) {
    case Q2HandState::activating:
      if (q2_raise_step(a, h.frame, ask.swap)) h.state = Q2HandState::ready;
      return Q2HandTurn::waits;
    case Q2HandState::dropping: {
      if (h.frame >= a.last_deactivate) return Q2HandTurn::lowered;
      const int to = h.frame + (ask.swap > 1 ? ask.swap : 1);
      h.frame = to < a.last_deactivate ? to : a.last_deactivate;
      return Q2HandTurn::waits;
    }
    case Q2HandState::ready:
      if (ask.lower) {
        h.state = Q2HandState::dropping;
        h.frame = a.last_idle + 1;
        return Q2HandTurn::waits;
      }
      if (!ask.attack) {
        q2_idle_step(a, p, h.frame, ask.draw);
        return Q2HandTurn::waits;
      }
      if (!ask.loaded) return Q2HandTurn::empty;
      h.state = Q2HandState::firing;  // from the first fire frame, in this same step
      h.frame = a.last_activate + 1;
      h.held_shots = 0;
      return Q2HandTurn::fires;
    case Q2HandState::firing:
      return Q2HandTurn::fires;
  }
  return Q2HandTurn::waits;
}

// A plain hand, for a caller that keeps nothing else beside it.
struct Q2Hand {
  Q2HandState state = Q2HandState::activating;
  int frame = 0;
  int held_shots = 0;  // the shots of a held trigger in a row
};

}  // namespace ge::classic
