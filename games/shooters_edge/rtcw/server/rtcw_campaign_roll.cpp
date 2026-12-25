// Single player characters rolling out of their enemy's aim (rtcw_campaign_roll.hpp).
//
// ge:summary Return to Castle Wolfenstein's roll aside: whether, which way, and while it lasts
// ge:keywords rtcw cast roll dodge evade elite-guard
// ge:skill shooter
// ge:test tests/rtcw_campaign_roll_test.cpp
#include "shooters_edge/rtcw/server/rtcw_campaign_roll.hpp"

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_cover.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;

// The roll's clip on its body, its last frame held a little.
bool goes_down(const RtcwThinker& t, sh::Vec3f way) {
  constexpr int32_t kHoldMs = 100, kFiresEarlyMs = 200;
  t.drive().ideal = ge::gen3::to_angles(way);
  const int32_t clip = rtcw_anims_event(t.game.anims, t.ps(), gc::kRtcwEventRoll, false, true);
  if (clip < 0) return false;
  const int32_t ms = clip + kHoldMs;
  t.ps().legs_timer = t.ps().torso_timer = ms;
  t.mood().hold_fire_until = t.now() + ms - kFiresEarlyMs;
  t.fight().rolled_at = t.now() + ms;
  return true;
}

}  // namespace

bool rtcw_campaign_dodges(const RtcwThinker& t) {
  constexpr int32_t kRestMs = 4000, kSideMs = 100, kRuns = 4, kRunMs = 200;
  constexpr float kFar = 0.8F, kLookS = 0.8F;  // of what its running speed would do in the time
  int32_t& last = t.c.dodged_at[t.at()];
  const gc::RtcwPlayerState& ps = t.ps();
  if (ps.weapon == 0 || ps.ground_entity != gc::kRtcwEntityWorld || last >= t.now() - kRestMs)
    return false;
  last = t.now();
  const int32_t enemy = t.mood().enemy;
  sh::Vec3f way = sh::angle_vectors(t.ear.bodies[static_cast<size_t>(enemy)].view).right;
  if (t.now() % (2 * kSideMs) < kSideMs) way = way * -1.0F;
  const RtcwPredict next =
      rtcw_campaign_swerve(t.game, t.c, t.slot, rtcw_campaign_hands_of(t.game, t.c, t.cast, t.slot),
                           way, kRuns, kRunMs, enemy);
  const bool down = static_cast<float>(ps.view_height) == ps.crouch_view_height;
  if (next.ground != gc::kRtcwEntityWorld ||
      sh::length(next.end - t.origin()) <= kLookS * t.attribute(A::kRunningSpeed) * kFar ||
      !rtcw_campaign_hits_from(t, enemy, next.end,
                               down ? ps.crouch_view_height : ps.stand_view_height))
    return false;
  t.fight().cover_at = 0;
  if (!goes_down(t, way)) return false;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kRoll);
  rtcw_campaign_roll(t);
  return true;
}

void rtcw_campaign_roll(const RtcwThinker& t) {
  constexpr int32_t kMovesMs = 1000, kDownMs = 500;
  constexpr float kSpeed = 300, kHurry = 1.5F;
  t.c.dodged_at[t.at()] = t.now();
  t.ps().entity_flags |= kRtcwFlagTurnsWhole;
  const bool has_enemy = t.mood().enemy >= 0;
  if (t.ps().torso_timer == 0) {
    if (t.fight().rolled_at < t.now()) {
      rtcw_campaign_turn_to(t, RtcwCastFunc::kBattle);
      return rtcw_campaign_battle(t);
    }
    if (has_enemy) rtcw_campaign_attack(t);
  }
  t.fight().crouch_until = t.now() + kDownMs;
  if (t.bots().lib != nullptr)
    ge::gen3::bot_act(t.bots().lib->hands[t.at()], ge::gen3::botact::kCrouch);
  if (t.think().changed_at > t.now() - kMovesMs) {
    if (t.bots().lib != nullptr)
      ge::gen3::bot_move(t.bots().lib->hands[t.at()], sh::angle_vectors(t.drive().ideal).forward,
                         kSpeed);
    t.think().pace = kHurry;
  } else if (has_enemy) {
    rtcw_campaign_attack(t);
  }
}

}  // namespace shooters_edge::server
