// The trigger with another game's weapon in the hands (rtcw_worn_hands.hpp).
//
// ge:summary Another game's weapon fired by its own clock from either release's hands
// ge:keywords rtcw classic-remix worn-hands refire rounds clip reserve
// ge:skill classic shooter
// ge:test tests/rtcw_worn_arms_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#endif

namespace ge::classic {

namespace {

constexpr int32_t kPressWaits = 2;  // RtcwMoveKeep::released_fire

struct Slots {
  int32_t clip, carried;
};
Slots slots_of(int32_t weapon, RtcwRelease release) {
  if (release == RtcwRelease::kSingle)
    return {rtcw_sp_clip_slot(weapon), rtcw_sp_ammo_slot(weapon)};
  const RtcwMpWeaponRow& row = rtcw_mp_weapon(weapon);
  return {row.clip_of, row.ammo_of};
}

// Whether the weapon holds all its rounds itself.
bool alone(int32_t weapon, RtcwRelease release) {
  static constexpr int32_t kSingle[] = {kRtcwWeaponGrenadeLauncher, kRtcwWeaponGrenadePineapple,
                                        kRtcwWeaponTesla, kRtcwWeaponFlamethrower};
  static constexpr int32_t kMulti[] = {kRtcwMpWeaponGrenadeLauncher, kRtcwMpWeaponGrenadePineapple,
                                       kRtcwMpWeaponTesla, kRtcwMpWeaponFlamethrower};
  return std::ranges::count(release == RtcwRelease::kSingle ? kSingle : kMulti, weapon) != 0;
}

void show(RtcwPlayerState& ps, const RtcwMoveKeep& keep, int32_t clip, bool again) {
  const int32_t was = ps.weapon_anim;
  if (keep.weapon_anim_timer > 0 || (!again && (was & ~kRtcwAnimToggle) == clip)) return;
  ps.weapon_anim = ((was & kRtcwAnimToggle) ^ kRtcwAnimToggle) | clip;
}

int32_t hasted(const RtcwPlayerState& ps, int32_t gap_ms) {
  constexpr double kHasty = 1.3;
  return ps.powerups[kRtcwPowerHaste] != 0 ? int32_t(double(gap_ms) / kHasty) : gap_ms;
}

// The shots of this step of a held fire run, begun if none is under way; -1: it is over, and the
// hands are free on the next.
int32_t run_step([[maybe_unused]] RtcwMoveKeep& keep, [[maybe_unused]] const RtcwWornArm& arm,
                 [[maybe_unused]] bool attack, [[maybe_unused]] int32_t have) {
#if SE_BUILT_Q2
  const Q2Arm& own = q2_arm(static_cast<Q2ArmId>(arm.run));
  if (keep.run_frame == 0) {
    keep.run_frame = own.frames.last_activate + 1;
    keep.run_shots = 0;
  }
  const Q2Firing step = q2_firing_step(own.frames, own.held, keep.run_frame, keep.run_shots, attack,
                                       have, attack && have > 0);
  if (!step.done) return step.shots;
  keep.run_frame = 0;
#endif
  return -1;
}

}  // namespace

int32_t rtcw_worn_rounds(const RtcwPlayerState& ps, int32_t weapon, RtcwRelease release) {
  const Slots s = slots_of(weapon, release);
  return std::max(ps.ammo_clip[s.clip], 0) + std::max(ps.ammo[s.carried], 0);
}

void rtcw_worn_spend(RtcwPlayerState& ps, int32_t weapon, RtcwRelease release, int32_t rounds) {
  const Slots s = slots_of(weapon, release);
  const int32_t first = std::clamp(ps.ammo_clip[s.clip], 0, rounds);
  ps.ammo_clip[s.clip] -= first;
  ps.ammo[s.carried] = std::max(ps.ammo[s.carried] - (rounds - first), 0);
}

void rtcw_worn_carry(RtcwPlayerState& ps, int32_t weapon, RtcwRelease release, int32_t rounds,
                     int32_t most) {
  const Slots s = slots_of(weapon, release);
  const int32_t room = most - rtcw_worn_rounds(ps, weapon, release);
  if (room <= 0) return;
  int32_t& to = alone(weapon, release) ? ps.ammo_clip[s.clip] : ps.ammo[s.carried];
  to = std::max(to, 0) + std::min(rounds, room);
}

int32_t rtcw_worn_change_ms(const RtcwWorn* worn, int32_t weapon, bool raising, int32_t own) {
  const RtcwWornArm* arm = rtcw_worn_arm(worn, weapon);
  if (arm == nullptr) return own;
  const int32_t theirs = raising ? arm->up_ms : arm->down_ms;
  return theirs > 0 ? theirs : own;
}

void rtcw_worn_press(const RtcwWorn& worn, const RtcwPlayerState& ps, RtcwMoveKeep& keep,
                     int32_t buttons) {
  if ((buttons & kRtcwButtonAttack) == 0) {
    if (keep.released_fire == 0) keep.released_fire = 1;
  } else if (keep.released_fire == 1 && ps.weapon_time > 0 && rtcw_worn_id(worn) == "q2") {
    keep.released_fire = kPressWaits;
  }
}

void rtcw_worn_trigger(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                       const RtcwMoveRules& rules, const RtcwBodyAnim& anim,
                       const RtcwWornArm& arm) {
  constexpr int32_t kEmptyMs = 500;   // until the next click
  constexpr int32_t kStreamMs = 150;  // faster than this, the hands keep firing as one motion
  const bool match = rules.release == RtcwRelease::kMulti;
  const int32_t busy = match ? int32_t(kRtcwMpHandsFiring) : int32_t(kRtcwSpHandsFiring);
  const bool down = (m.cmd.buttons & kRtcwButtonAttack) != 0;
  const bool runs_on = keep.run_frame != 0;
  if (!down && !runs_on && keep.released_fire != kPressWaits) {
    if (ps.weapon_state == busy) show(ps, keep, kRtcwHandsIdle1, false);
    ps.weapon_state = 0;
    ps.weapon_time = ps.weapon_delay = 0;
    return;
  }
  const bool leans = rules.reloading || ps.lean != 0;
  if (leans && !runs_on) return;
  ps.weapon_state = busy;
  const int32_t rounds = rtcw_worn_rounds(ps, ps.weapon, rules.release);
  if (!runs_on && (arm.run >= 0 ? 1 : arm.cost) > rounds) {
    rtcw_add_event(ps, match ? kRtcwMpEventNoAmmo : kRtcwSpEventNoAmmo);
    show(ps, keep, kRtcwHandsIdle1, false);
    ps.weapon_time += kEmptyMs;
    return;
  }
  int32_t shots = 0;  // the event's word for a step of a run, 0 for a whole shot
  if (arm.run >= 0) {
    shots = run_step(keep, arm, down && !leans, rounds);
    if (shots <= 0) {
      keep.released_fire = down ? 0 : keep.released_fire;
      show(ps, keep, kRtcwHandsIdle1, false);
      ps.weapon_time += hasted(ps, arm.gap_ms);
      return;
    }
  }
  // What waits takes its rounds as it goes (rtcw_worn_shots.hpp).
  if (arm.waits_ms == 0)
    rtcw_worn_spend(ps, ps.weapon, rules.release, shots > 0 ? shots : arm.cost);
  const bool stream = arm.gap_ms <= kStreamMs;
  if (anim.event != nullptr) anim.event(anim.ctx, ps, kRtcwBodyFire, stream, true);
  show(ps, keep, kRtcwHandsAttack1, !stream);
  rtcw_add_event(ps, match ? kRtcwMpEventFire : kRtcwSpEventFire, shots);
  keep.released_fire = 0;
  keep.last_fire_time = m.cmd.server_time;
  ps.weapon_time += hasted(ps, arm.gap_ms);
}

}  // namespace ge::classic
