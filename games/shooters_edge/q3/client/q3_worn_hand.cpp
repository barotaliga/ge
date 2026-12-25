// The hand another game's weapon is held in (q3_worn_hand.hpp).
//
// ge:summary A worn view model's frame stepped: Quake II's hand, Quake's fire runs, any other's
// ge:keywords q3-worn-hand q3_worn_hand_step view-model hand-frame remix cr_items one-path
// ge:skill classic shooter
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#include "shooters_edge/q3/client/q3_worn_hand.hpp"

#include <cstdlib>

#include "shooters_edge/classic/axe_swing.hpp"

#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_arms.hpp"
#endif

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

constexpr int32_t kStepMs = 100;  // a step of the hand, and a view model's frame
constexpr int32_t kLostMs = 600;  // unseen this long, the hand starts over at rest
// Two readings of one shot differ by less: its time is read off a clock that is drawn, not sent.
constexpr int32_t kSameShotMs = 60;

// Whether a shot is new to the hand; it is then the hand's last.
bool new_shot(Q3WornHand& h, const Q3WornHandIn& in, bool first) {
  if (in.flash_ms < 0) return false;
  const int32_t at = in.shot_stamp != 0 ? in.shot_stamp : in.now_ms - in.flash_ms;
  const bool same = h.shot_known && std::abs(at - h.shot_ms) < kSameShotMs;
  h.shot_ms = at;
  h.shot_known = true;
  return !same && (!first || in.flash_ms < kStepMs);
}

// The frame a run of a frame a step shows, and the one before it: `frame_of(step)`.
template <class FrameOf>
Q3WornHandFrame run_frame(const Q3WornHand& h, int32_t now_ms, FrameOf frame_of) {
  const int32_t since = h.running ? now_ms - h.run_ms : -1;
  if (since < 0) return {frame_of(-1), frame_of(-1), 0};
  const int32_t step = since / kStepMs;
  return {frame_of(step - 1), frame_of(step),
          1.0f - static_cast<float>(since % kStepMs) / static_cast<float>(kStepMs)};
}

// Whether the weapon's shots run into one another while the trigger is held.
bool runs_on(const profiles::WeaponRow& row) {
  using profiles::Fire;
  constexpr float kNonStop = 0.25f;  // s between shots
  return row.fire == Fire::spike || row.fire == Fire::beam || row.fire == Fire::flame ||
         (row.fire == Fire::pellets && row.refire < kNonStop);
}

// A weapon that goes round its run: from the first shot of a pull until a step after the last.
void loop_run(Q3WornHand& h, const Q3WornHandIn& in, bool shot) {
  if (shot && !h.running) {
    h.running = true;
    h.run_ms = in.now_ms - in.flash_ms;
  }
  if (h.running && !in.firing && in.flash_ms > kStepMs) h.running = false;
}
void single_run(Q3WornHand& h, const Q3WornHandIn& in, bool shot) {
  if (!shot) return;
  h.running = true;
  h.run_ms = in.now_ms - in.flash_ms;
}

#if SE_BUILT_Q2
// One step of Quake II's hand: a held weapon fires while the trigger is, any other once a shot.
void q2_step(Q3WornHand& h, const gc::Q2Arm& arm, int id, const Q3WornHandIn& in, bool attack) {
  h.before = h.q2.frame;
  const gc::Q2HandAsk ask{
      .attack = attack,
      .lower = in.lowering,
      .draw = gc::q2_pause_draw(static_cast<uint32_t>(h.step_ms / kStepMs), in.who)};
  if (gc::q2_hand_turn(arm.frames, gc::kQ2ArmPauses[id], h.q2, ask) != gc::Q2HandTurn::fires)
    return;  // put away, it stays down: the rules bring the next one up
  const gc::Q2Firing f = gc::q2_firing_step(arm.frames, arm.held, h.q2.frame, h.q2.held_shots,
                                            attack, 1 << 20, attack);
  if (f.done) h.q2.state = gc::Q2HandState::ready;
}

Q3WornHandFrame q2_frame(Q3WornHand& h, gc::Q2ArmId arm_id, const Q3WornHandIn& in, bool first,
                         bool taken, bool shot) {
  const int id = static_cast<int>(arm_id);
  const gc::Q2Arm& arm = gc::q2_arm(arm_id);
  const bool held = arm.held != gc::Q2Held::once;
  if (first) {
    h.q2 = {gc::Q2HandState::ready, arm.frames.last_fire + 1, 0};
    h.before = h.q2.frame;
    h.step_ms = in.now_ms;
  } else if (taken || (h.q2.state == gc::Q2HandState::dropping && !in.lowering)) {
    gc::q2_hand_take(h.q2);
    h.before = 0;
    h.step_ms = in.now_ms;
  }
  // The rules' own clock let the weapon go: the hand is free with it.
  if (in.lowering && h.q2.state != gc::Q2HandState::dropping) {
    h.q2.state = gc::Q2HandState::ready;
    q2_step(h, arm, id, in, false);
    h.step_ms = in.now_ms;
  }
  // A shot is the moment itself, so its first fire frame is stepped at once.
  const bool idle = h.q2.state != gc::Q2HandState::firing;
  if (shot && !in.lowering && (idle || !held)) {
    h.q2.state = gc::Q2HandState::ready;
    q2_step(h, arm, id, in, true);
    h.step_ms = in.now_ms - in.flash_ms;
  }
  for (; in.now_ms - h.step_ms >= kStepMs; h.step_ms += kStepMs) {
    const bool firing = h.q2.state == gc::Q2HandState::firing;
    q2_step(h, arm, id, in, held && firing && in.firing);
  }
  const auto into = static_cast<float>(in.now_ms - h.step_ms) / static_cast<float>(kStepMs);
  return {h.before, h.q2.frame, 1.0f - into};
}
#endif

}  // namespace

Q3WornHandFrame q3_worn_hand_step(Q3WornHand& h, const profiles::WeaponRow& row,
                                  [[maybe_unused]] bool quake, const Q3WornHandIn& in, int frames) {
  const int32_t gone = in.now_ms - h.seen_ms;
  const bool first = h.weapon == 0 || gone < 0 || gone > kLostMs;
  const bool taken = !first && in.weapon != h.weapon;
  if (first || taken) h = {.weapon = in.weapon};
  h.seen_ms = in.now_ms;
  const bool shot = new_shot(h, in, first || taken);

  Q3WornHandFrame at;
  bool done = false;
#if SE_BUILT_Q2
  if (profiles::fire_is_q2(row.fire)) {
    const int id = static_cast<int>(row.fire) - static_cast<int>(profiles::kFireQ2First);
    at = q2_frame(h, static_cast<gc::Q2ArmId>(id), in, first, taken, shot);
    done = true;
  }
#endif
#if SE_BUILT_Q1
  if (!done && quake && row.slot >= 1 && row.slot <= gc::kQ1ArmCount) {
    const auto id = static_cast<gc::Q1ArmId>(row.slot - 1);
    if (gc::kQ1ArmFrames[row.slot - 1].loops)
      loop_run(h, in, shot);
    else
      single_run(h, in, shot);
    const int swing = gc::q1_axe_swing(static_cast<float>(h.shot_ms) / 1000.0f);
    at = run_frame(h, in.now_ms, [&](int step) { return gc::q1_view_frame(id, step, swing); });
    done = true;
  }
#endif
  if (!done) {
    const int run = frames - 1;
    const bool round = runs_on(row);
    if (round)
      loop_run(h, in, shot);
    else
      single_run(h, in, shot);
    at = run_frame(h, in.now_ms, [&](int step) {
      if (step < 0 || run < 1) return 0;
      if (round) return 1 + step % run;
      return step < run ? 1 + step : 0;
    });
  }
  const auto fits = [frames](int f) { return f >= 0 && f < frames ? f : 0; };
  return {fits(at.before), fits(at.frame), at.back};
}

}  // namespace shooters_edge::client
