// The hand another game's weapon is held in (worn_hand.hpp).
//
// ge:summary A worn view model's frame stepped: Quake II's hand, Quake's fire runs, any other's
// ge:keywords worn-hand worn_hand_step view-model hand-frame remix cr_items one-path
// ge:skill classic shooter
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#include "shooters_edge/client/held/worn_hand.hpp"

#include <cstdlib>

#include "shooters_edge/classic/axe_swing.hpp"

#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#endif

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

constexpr int32_t kStepMs = 100;  // a step of the hand, and a view model's frame
constexpr int32_t kLostMs = 600;  // unseen this long, the hand starts over at rest
// Two readings of one shot differ by less: its time is read off a clock that is drawn, not sent.
constexpr int32_t kSameShotMs = 60;

// Whether a shot is new to the hand; it is then the hand's last.
bool new_shot(WornHand& h, const WornHandIn& in, bool first) {
  if (in.flash_ms < 0) return false;
  const int32_t at = in.shot_stamp != 0 ? in.shot_stamp : in.now_ms - in.flash_ms;
  const bool same = h.shot_known && std::abs(at - h.shot_ms) < kSameShotMs;
  h.shot_ms = at;
  h.shot_known = true;
  return !same && (!first || in.flash_ms < kStepMs);
}

// The frame a run of a frame a step shows, and the one before it: `frame_of(step)`.
template <class FrameOf>
WornHandFrame run_frame(const WornHand& h, int32_t now_ms, FrameOf frame_of) {
  const int32_t since = h.running ? now_ms - h.run_ms : -1;
  if (since < 0) return {frame_of(-1), frame_of(-1), 0};
  const int32_t step = since / kStepMs;
  return {frame_of(step - 1), frame_of(step),
          1.0f - static_cast<float>(since % kStepMs) / static_cast<float>(kStepMs)};
}

// A weapon that goes round its run: from the first shot of a pull until a step after the last.
void loop_run(WornHand& h, const WornHandIn& in, bool shot) {
  if (shot && !h.running) {
    h.running = true;
    h.run_ms = in.now_ms - in.flash_ms;
  }
  if (h.running && !in.firing && in.flash_ms > kStepMs) h.running = false;
}
void single_run(WornHand& h, const WornHandIn& in, bool shot) {
  if (!shot) return;
  h.running = true;
  h.run_ms = in.now_ms - in.flash_ms;
}

#if SE_BUILT_Q2
// One step of Quake II's hand: a held weapon fires while the trigger is, any other once a shot.
void q2_step(WornHand& h, const gc::Q2Arm& arm, int id, const WornHandIn& in, bool attack) {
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

WornHandFrame q2_frame(WornHand& h, gc::Q2ArmId arm_id, const WornHandIn& in, bool first,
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

WornHandFrame worn_hand_step(WornHand& h, const WornArm& arm, const WornHandIn& in, int frames) {
  const int32_t gone = in.now_ms - h.seen_ms;
  const bool first = h.weapon == 0 || gone < 0 || gone > kLostMs;
  const bool taken = !first && in.weapon != h.weapon;
  if (first || taken) h = {.weapon = in.weapon};
  h.seen_ms = in.now_ms;
  const bool shot = new_shot(h, in, first || taken);

  WornHandFrame at;
  bool done = false;
#if SE_BUILT_Q2
  if (arm.game == "q2" && arm.id >= 0 && arm.id < gc::kQ2ArmCount) {
    at = q2_frame(h, static_cast<gc::Q2ArmId>(arm.id), in, first, taken, shot);
    done = true;
  }
#endif
#if SE_BUILT_Q1
  if (arm.game == "q1" && arm.id >= 0 && arm.id < gc::kQ1ArmCount) {
    const auto id = static_cast<gc::Q1ArmId>(arm.id);
    if (gc::kQ1ArmFrames[arm.id].loops)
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
    const bool round = arm.runs_on;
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
