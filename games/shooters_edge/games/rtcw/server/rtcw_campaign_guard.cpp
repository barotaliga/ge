// The warrior zombie's shield and the monsters that charge (rtcw_campaign_guard.hpp).
//
// ge:summary Return to Castle Wolfenstein's warrior zombie on guard, and which monsters charge
// ge:keywords rtcw cast warrior-zombie guard shield defense charging helga flaming-zombie own-move
// ge:skill shooter
// ge:test tests/rtcw_campaign_blows_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guard.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"

namespace shooters_edge::server {

namespace {

using C = gc::RtcwCastCharacter;

RtcwGuard& shield(const RtcwThinker& t) { return t.c.guards[t.at()]; }

void charges(const RtcwThinker& t, bool on) {
  rtcw_anims_tell(t.game.anims, t.slot, gc::kRtcwCondCharging, on ? 1 : 0);
}

void ducks(const RtcwThinker& t) {
  if (t.bots().lib != nullptr)
    ge::gen3::bot_act(t.bots().lib->hands[t.at()], ge::gen3::botact::kCrouch);
}

const RtcwWatchBody& enemy_of(const RtcwThinker& t) {
  return t.ear.bodies[static_cast<size_t>(t.mood().enemy)];
}

float enemy_away(const RtcwThinker& t) { return sh::length(t.origin() - enemy_of(t).body.origin); }

// Whether its enemy holds a gun and looks at it: within 11 degrees from close by, 39 from 512
// units on.
bool looked_at(const RtcwThinker& t) {
  constexpr float kNarrow = 0.98F, kWider = 0.2F, kFar = 512;
  const int32_t weapon = t.game.clients[static_cast<size_t>(t.mood().enemy)].weapon;
  if (weapon < gc::kRtcwWeaponLuger || weapon > gc::kRtcwWeaponClassSpecial) return false;
  sh::Vec3f way = t.origin() - enemy_of(t).body.origin;
  const float away = std::min(sh::length(way), kFar);
  sh::normalize(way);
  return sh::dot(way, sh::angle_vectors(enemy_of(t).view).forward) >=
         kNarrow - kWider * (away / kFar);
}

// The crouched way it goes at an enemy it was seen by.
bool advances(const RtcwThinker& t) {
  constexpr int32_t kLatelyMs = 5000;
  constexpr float kNearest = 200, kFarthest = 600;
  if (t.mood().enemy < 0 || t.ps().ground_entity == gc::kRtcwEntityNone) return false;
  const float away = enemy_away(t);
  const sh::Vec3f facing = sh::angle_vectors(enemy_of(t).view).forward;
  return t.seen(t.mood().enemy).direct_at > t.now() - kLatelyMs && away > kNearest &&
         away < kFarthest && sh::dot(t.origin() - enemy_of(t).body.origin, facing) > 0;
}

// Whether it used the weapon within `ms`.
bool lately(const RtcwThinker& t, int32_t weapon, int32_t ms) {
  const int32_t at = t.arms().fired_at[static_cast<size_t>(weapon)];
  return at != 0 && at > t.now() - ms;
}

}  // namespace

bool rtcw_campaign_guard_start(const RtcwThinker& t) {
  constexpr int32_t kApartMs = 3000, kHoldsMs = 3000;
  constexpr float kLeast = 128;
  int32_t& last = t.c.guarded_at;
  if (last > t.now() - kApartMs) return false;
  last = t.now();
  if (t.think().follow >= 0 || enemy_away(t) < kLeast || !looked_at(t)) return false;
  rtcw_campaign_attack_clip(t);
  t.ps().torso_timer = t.ps().legs_timer = kHoldsMs;
  shield(t) = RtcwGuard::kWhole;
  charges(t, true);
  return true;
}

void rtcw_campaign_guard(const RtcwThinker& t) {
  constexpr int32_t kLowersMs = 100, kLeastMs = 1500;
  int32_t& used_at = t.arms().fired_at[static_cast<size_t>(t.arms().weapon)];
  if (shield(t) != RtcwGuard::kWhole) {
    if (used_at < t.now() - kLowersMs) rtcw_campaign_fight_or_idle(t);
    return;
  }
  const auto lowers = [&] {
    shield(t) = RtcwGuard::kNone;
    t.ps().torso_timer = t.ps().legs_timer = 0;
  };
  if (t.mood().enemy < 0 || t.c.dangers[t.at()].on(t.now())) return lowers();
  if (t.think().changed_at < t.now() - kLeastMs &&
      (!rtcw_campaign_aware(t, t.mood().enemy, true) || !looked_at(t)))
    return lowers();
  used_at = t.now();
  if (t.ps().torso_timer == 0) return lowers();
  rtcw_campaign_aim(t);
  ducks(t);
}

void rtcw_campaign_carries_on(const RtcwThinker& t) {
  constexpr int32_t kAfterSpiritMs = 12000, kAfterSwingMs = 6000;
  RtcwGuard& guard = shield(t);
  if (t.think().func != RtcwCastFunc::kOwnMove) guard = RtcwGuard::kNone;
  switch (t.cast.setup.character) {
    case C::kWarriorZombie: {
      const bool goes = advances(t);
      if (goes) ducks(t);
      if (guard != RtcwGuard::kWhole) guard = goes ? RtcwGuard::kMost : RtcwGuard::kNone;
      rtcw_anims_tell(t.game.anims, t.slot, gc::kRtcwCondDefense, goes ? 1 : 0);
      break;
    }
    case C::kHelga: {
      const bool on = lately(t, gc::kRtcwWeaponMonsterAttack2, kAfterSpiritMs) ||
                      lately(t, gc::kRtcwWeaponMonsterAttack1, kAfterSwingMs);
      charges(t, on);
      if (on && t.think().stride == RtcwStride::kWalk) t.think().stride = RtcwStride::kOwn;
      break;
    }
    case C::kZombie:
      if (rtcw_cast_holds(t.ps(), gc::kRtcwWeaponMonsterAttack1)) charges(t, true);
      break;
    default:
      break;
  }
}

}  // namespace shooters_edge::server
