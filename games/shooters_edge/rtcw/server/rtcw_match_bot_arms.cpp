// What a multiplayer bot of Return to Castle Wolfenstein blows up and calls down
// (rtcw_match_bot_arms.hpp).
//
// ge:summary Return to Castle Wolfenstein's bots foresee a throw, call a strike, man a gun
// ge:keywords rtcw match bots grenade throw airstrike smoke artillery binoculars mounted-gun
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_bot_arms.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "gen3/angles.hpp"
#include "gen3/figure.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/rtcw/server/rtcw_missile_path.hpp"
#include "shooters_edge/rtcw/server/rtcw_mounted_gun.hpp"

namespace shooters_edge::server {

namespace {

constexpr float kMates = 1.1f, kSelf = 1.15f;  // of a blast's reach: how far off its own must be

RtcwTrace line(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  return ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                               gc::rtcw_mask_shot(false));
}

// Whether one of its own, or itself, is within `reach` of `at`.
bool harms_own(const RtcwBotTurn& t, sh::Vec3f at, float reach) {
  if (sh::length(t.origin - at) < reach * kSelf) return true;
  for (int32_t n = 0; n < int32_t(t.r.seats.size()); ++n) {
    if (n == t.slot || t.r.seats[size_t(n)].team != t.team || !rtcw_bot_stands(t.r, n)) continue;
    if (sh::length(t.r.game.ents[size_t(n)].r.origin - at) < reach * kMates) return true;
  }
  return false;
}

// The best throw found for its toss, with `burns_ms` of fuse left as it leaves the hand.
void aim_toss(RtcwBotTurn& t, const gc::RtcwCharge& charge, int32_t burns_ms) {
  static constexpr std::array<float, 10> kPitches{35, 20, 10, 2, -6, -14, -22, -30, -38, -46};
  constexpr float kNear = 0.55f, kSmokeNear = 260, kOff = 6;
  RtcwBotToss& x = t.bot.toss;
  const bool smoke = charge.weapon == gc::kRtcwMpWeaponSmokeGrenade;
  const float near = smoke ? kSmokeNear : charge.reach * kNear;
  const float yaw = ge::gen3::to_angles(x.at - t.eye).y;
  float best = 1e9f;
  x.lands = false;
  for (const float pitch : kPitches) {
    const sh::Vec3f view{pitch, yaw, 0};
    const RtcwMissileEnd end =
        rtcw_missile_foresee(t.r.game, rtcw_match_throw(t.r, t.slot, charge, view), t.now,
                             t.now + burns_ms, RtcwForesee::kBurst);
    if (!end.bursts) continue;
    const float misses = sh::length(end.at - x.at);
    if (misses >= best) continue;
    best = misses;
    x.view = view;
    const RtcwTrace between = line(t.r, end.at + sh::Vec3f{0, 0, kOff}, x.at, gc::kRtcwEntityNone);
    const bool open = between.fraction == 1 || between.entity == x.entity;
    x.lands = misses < near && (smoke || open) && !harms_own(t, end.at, charge.reach);
  }
}

bool turned_to(const RtcwBotTurn& t, sh::Vec3f view) {
  constexpr float kWithin = 2;
  return std::abs(ge::gen3::angle_apart(t.ps.view_angles[0], view.x)) < kWithin &&
         std::abs(ge::gen3::angle_apart(t.ps.view_angles[1], view.y)) < kWithin;
}

void begin_toss(RtcwBotTurn& t, int32_t weapon, int32_t entity, sh::Vec3f at) {
  constexpr int32_t kTriesMs = 2500;
  t.bot.toss = {
      .weapon = weapon, .entity = entity, .at = at, .view = {}, .until_ms = t.now + kTriesMs};
}

}  // namespace

bool rtcw_bot_open_sky(const RtcwGameRules& r, sh::Vec3f at) {
  constexpr float kHigh = 4096;
  const RtcwTrace up = line(r, at, at + sh::Vec3f{0, 0, kHigh}, gc::kRtcwEntityNone);
  return up.fraction == 1 || (up.surface_flags & kRtcwSurfaceSwallows) != 0;
}

int32_t rtcw_bot_grenade(const gc::RtcwPlayerState& ps) {
  for (const int32_t w : {gc::kRtcwMpWeaponGrenadeLauncher, gc::kRtcwMpWeaponGrenadePineapple})
    if (rtcw_bot_carries(ps, w) && rtcw_bot_loaded(ps, w)) return w;
  return 0;
}

void rtcw_bot_minds_blasts(RtcwBotTurn& t) {
  constexpr float kNearest = 320, kFarthest = 1000, kFar = 1100;
  constexpr int32_t kEachMs = 1000, kRestMs = 12000, kCallsForMs = 3000, kFreshMs = 900;
  constexpr double kOften = 0.2;
  RtcwBot& b = t.bot;
  if (b.toss.weapon != 0 || b.call.until_ms != 0 || b.enemy < 0 || t.now < b.next_toss_ms) return;
  if (t.now - b.enemy_since < rtcw_bot_reacts_ms(b) || t.now - b.enemy_seen > kFreshMs) return;
  b.next_toss_ms = t.now + kEachMs;
  const sh::Vec3f at = t.r.game.ents[size_t(b.enemy)].r.origin;
  const float away = sh::length(at - t.origin);
  const bool calls = t.r.match.players[size_t(t.slot)].play_as == gc::kRtcwMpLieutenant;
  const int32_t full = t.r.set.lieutenant_charge_ms;
  if (calls && away > kNearest && rtcw_bot_open_sky(t.r, at)) {
    const bool sees_far = (t.ps.stats[gc::kRtcwStatKeys] & 1 << gc::kRtcwMpKeyBinocs) != 0;
    if (away > kFar && sees_far && rtcw_bot_charged(t, full + 1) && b.enemy_seen == t.now) {
      b.call = {.at = at, .since_ms = t.now, .until_ms = t.now + kCallsForMs};
      b.next_toss_ms = t.now + kRestMs;
      return;
    }
    if (away <= kFarthest && rtcw_bot_charged(t, full / 2) &&
        rtcw_bot_carries(t.ps, gc::kRtcwMpWeaponSmokeGrenade)) {
      begin_toss(t, gc::kRtcwMpWeaponSmokeGrenade, b.enemy, at);
      b.next_toss_ms = t.now + kRestMs;
      return;
    }
  }
  const int32_t grenade = rtcw_bot_grenade(t.ps);
  if (grenade == 0 || away < kNearest || away > kFarthest) return;
  if (ge::core::next(t.bots.dice) > kOften) return;
  begin_toss(t, grenade, b.enemy, at);
  b.next_toss_ms = t.now + kRestMs;
}

void rtcw_bot_clears(RtcwBotTurn& t) {
  const RtcwBotGoal& g = t.bot.goal;
  const int32_t grenade = rtcw_bot_grenade(t.ps);
  if (grenade == 0) {
    rtcw_bot_gives_up(t);
  } else if (t.bot.toss.weapon == 0 && t.now >= t.bot.next_toss_ms) {
    constexpr int32_t kRestMs = 3500;  // the last one has burst by then
    begin_toss(t, grenade, g.entity, g.middle);
    t.bot.next_toss_ms = t.now + kRestMs;
  }
}

bool rtcw_bot_throws(RtcwBotTurn& t) {
  constexpr int32_t kLetsGoAt = 2300, kMustAt = 900, kAimsEachMs = 100, kWholeMs = 4000;
  RtcwBotToss& x = t.bot.toss;
  if (x.weapon == 0) return false;
  const gc::RtcwCharge* charge = gc::rtcw_mp_charge(x.weapon);
  const bool smoke = x.weapon == gc::kRtcwMpWeaponSmokeGrenade;
  const bool in_hand = t.ps.weapon == x.weapon;
  const int32_t left = in_hand && !smoke ? t.ps.grenade_time_left : 0;
  const bool gone = x.lit && (smoke ? !rtcw_bot_charged(t, 1000) : left == 0);
  if (gone) ++t.bot.tossed;
  if (gone || charge == nullptr || (left == 0 && t.now >= x.until_ms)) {
    x = {};
    return false;
  }
  const bool at_player = x.entity >= 0 && size_t(x.entity) < t.r.seats.size();
  if (at_player && t.bot.enemy == x.entity && t.bot.enemy_seen == t.now)
    x.at = t.r.game.ents[size_t(x.entity)].r.origin;
  if (t.now >= x.aims_ms) {
    aim_toss(t, *charge, smoke ? kWholeMs : left > 0 ? std::min(left, kLetsGoAt) : kLetsGoAt);
    x.aims_ms = t.now + kAimsEachMs;
  }
  t.weapon = x.weapon;
  t.looks_along = x.view;
  const bool good = x.lands && turned_to(t, x.view);
  if (smoke) {
    t.fires = in_hand && good;
    x.lit = x.lit || t.fires;
    return true;
  }
  // Lit it is held, and let go by no longer pressing.
  if (left == 0) {
    t.fires = in_hand && good;
  } else {
    x.lit = true;
    t.fires = left > kLetsGoAt || (!good && left > kMustAt);
  }
  return true;
}

bool rtcw_bot_calls(RtcwBotTurn& t) {
  constexpr int32_t kSteadyMs = 400;
  RtcwBotCall& c = t.bot.call;
  if (c.until_ms == 0) return false;
  const bool answered = t.ps.class_weapon_time >= c.since_ms;
  if (answered) ++t.bot.called;
  if (answered || t.now >= c.until_ms) {
    c = {};
    return false;
  }
  t.zooms = true;
  t.looks_at = c.at;
  t.exactly = true;
  const bool looks = (t.ps.entity_flags & gc::kRtcwEntityZooming) != 0;
  t.fires =
      looks && t.now - c.since_ms >= kSteadyMs && turned_to(t, ge::gen3::to_angles(c.at - t.eye));
  return true;
}

bool rtcw_bot_mans(RtcwBotTurn& t) {
  constexpr float kBehind = 700, kAtGun = 48;
  constexpr int32_t kPressMs = 200, kStaysMs = 25000, kTriesMs = 3000;
  RtcwBot& b = t.bot;
  const RtcwGunPost* held = rtcw_gun_of(t.r.game.guns, t.slot);
  if (!held) {
    const RtcwGunPost* g =
        b.goal.deed == RtcwBotDeed::kMan ? rtcw_gun_at(t.r.game.guns, b.goal.entity) : nullptr;
    if (!g) return false;
    sh::Vec3f off = b.goal.at - t.origin;
    off.z = 0;
    if (sh::length(off) > kAtGun) {
      b.mans_until = t.now + kTriesMs;
      return false;
    }
    if (t.now >= b.mans_until || g->user >= 0 || g->wrecked) {
      rtcw_bot_gives_up(t);
      return false;
    }
    t.looks_at = t.r.game.ents[size_t(g->entity)].r.origin;
    t.exactly = true;
    t.uses = t.now / kPressMs % 2 == 0;
    if (t.uses) b.stays_ms = 0;
    return true;
  }
  if (b.stays_ms == 0) {
    ++b.manned;
    b.stays_ms = t.now + kStaysMs;
  }
  bool leaves = b.goal.deed != RtcwBotDeed::kMan || t.now >= b.stays_ms;
  t.looks_along = held->rest;
  if (b.enemy >= 0) {
    const sh::Vec3f at = t.r.game.ents[size_t(b.enemy)].r.origin;
    const sh::Vec3f to = ge::gen3::to_angles(at - t.eye);
    if (std::abs(ge::gen3::angle_apart(to.y, held->rest.y)) <= held->arc_h) {
      t.looks_along.reset();
      t.looks_at = at;
      t.fires = b.enemy_seen == t.now && t.now - b.enemy_since >= rtcw_bot_reacts_ms(b);
      b.stays_ms = std::max(b.stays_ms, t.now + kTriesMs);
    } else if (sh::length(at - t.origin) < kBehind) {
      leaves = true;
    }
  }
  if (leaves) {
    t.uses = t.now / kPressMs % 2 == 0;
    if (b.goal.deed == RtcwBotDeed::kMan) rtcw_bot_gives_up(t);
  }
  return true;
}

}  // namespace shooters_edge::server
