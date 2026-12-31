// This game's weapon in a hand of another game's (rtcw_lent_hand.hpp).
//
// ge:summary The clips, the trigger, the stride and the landings of a weapon lent to other rules
// ge:keywords rtcw classic-remix rtcwlenthand lent-hand held-weapon hands-clips
// ge:skill render classic
// ge:test tests/rtcw_lent_hand_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_lent_hand.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

constexpr int32_t kStartsAgain = 1 << 9;  // turns over with each clip begun
constexpr int32_t kRaiseMs = 250;
constexpr float kStepsPerMs = 0.4F;  // of the stride's 256
constexpr float kWalks = 5;          // units a second; slower stands still
constexpr double kPi = 3.14159265358979323846;

// How far the view of one who came down at `speed` drops, units.
float dip_of(float speed) {
  struct Fall {
    float over, dip;
  };
  static constexpr Fall kFalls[] = {{800, -24}, {600, -16}, {270, -8}};
  for (const Fall& f : kFalls)
    if (speed > f.over) return f.dip;
  return 0;
}

// These keep one clip going from shot to shot.
bool runs_on(int32_t weapon) {
  return weapon == gc::kRtcwWeaponVenom || weapon == gc::kRtcwWeaponMp40 ||
         weapon == gc::kRtcwWeaponThompson || weapon == gc::kRtcwWeaponSten;
}

}  // namespace

int32_t RtcwLentHand::clip_of(const RtcwLentSays& lent, int32_t now_ms) {
  const int32_t playing = clip_ & ~kStartsAgain;
  const auto begin = [&](int32_t clip) { return clip_ = clip | (~clip_ & kStartsAgain); };
  const bool fresh = lent.shot_ms >= 0 && std::exchange(shot_, lent.shot) != lent.shot;
  if (fresh) {
    raised_ = false;
    const bool on = runs_on(weapon_) && playing == gc::kRtcwHandsAttack1;
    return on ? clip_ : begin(gc::kRtcwHandsAttack1);
  }
  const bool away = lent.lowered > 0 && !lent.raising;
  int32_t wanted = gc::kRtcwHandsIdle1;
  if (away)
    wanted = gc::kRtcwHandsDrop;
  else if (lent.lowered > 0 || (raised_ && now_ms - taken_ms_ < kRaiseMs))
    wanted = gc::kRtcwHandsRaise;
  else if (lent.shot_ms >= 0 && lent.shot_ms < gc::rtcw_gap_after_shot_sp(weapon_))
    wanted = gc::kRtcwHandsAttack1;
  return wanted == playing ? clip_ : begin(wanted);
}

void RtcwLentHand::walk(const RtcwLentSays& lent, int32_t now_ms) {
  constexpr int32_t kMostMs = 200;  // a longer frame is a pause
  const float speed = std::hypot(lent.velocity[0], lent.velocity[1]);
  if (lent.on_ground) {
    const auto passed = static_cast<float>(std::clamp(now_ms - now_ms_, 0, kMostMs));
    stride_ = speed > kWalks ? std::fmod(stride_ + kStepsPerMs * passed, 256.0F) : 0;
    if (!grounded_ && dip_of(fall_) < 0) dip_ = dip_of(fall_), landed_ms_ = now_ms;
  } else {
    fall_ = std::max(0.0F, -lent.velocity[2]);
  }
  grounded_ = lent.on_ground;
}

RtcwHeldTold RtcwLentHand::step(const RtcwLentSays& lent, const float (&feet)[3], float fov,
                                int32_t now_ms) {
  if (now_ms < now_ms_) *this = {};  // another level's clock
  const bool begins = now_ms_ < 0;
  if (begins) now_ms_ = now_ms, shot_ = lent.shot;
  walk(lent, now_ms);
  now_ms_ = now_ms;
  if (lent.weapon != weapon_) {
    weapon_ = lent.weapon;
    taken_ms_ = now_ms;
    raised_ = !begins;
  }
  RtcwHeldTold told;
  told.weapon = weapon_;
  if (weapon_ == 0) return told;
  told.anim = clip_of(lent, now_ms);
  told.shown = lent.shown;
  // Of the weapon in hand alone: one taken up does not flash for the last one's shot.
  if (lent.shot_ms >= 0 && now_ms - lent.shot_ms >= taken_ms_)
    told.shot_at_ms = std::max(1, now_ms - lent.shot_ms);
  constexpr int32_t kFrame = 50;  // the rules may tell a shot a tick late
  told.firing = told.shooting =
      told.shot_at_ms > 0 && lent.shot_ms < gc::rtcw_gap_after_shot_sp(weapon_) + kFrame;
  std::copy_n(feet, 3, told.lit_at);
  told.grounded = lent.on_ground;
  std::copy_n(lent.velocity, 3, told.velocity);
  told.sway.speed = std::hypot(lent.velocity[0], lent.velocity[1]);
  const auto steps = static_cast<int32_t>(stride_);
  told.sway.bob =
      std::fabs(static_cast<float>(ge::core::libm::sin(double(steps & 127) / 127.0 * kPi)));
  told.sway.odd_step = (steps & 128) != 0;
  told.sway.landing = dip_;
  told.sway.landed_ms = now_ms - landed_ms_;
  told.sway.now_ms = now_ms;
  told.sway.fov = fov;
  return told;
}

}  // namespace shooters_edge::client
