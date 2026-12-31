// What a multiplayer bot of Return to Castle Wolfenstein blows up and calls down
// (rtcw_match_bot_arms.hpp).
//
// ge:summary Return to Castle Wolfenstein's bots foresee a throw, call a strike, man a gun
// ge:keywords rtcw match bots grenade throw airstrike smoke artillery binoculars mounted-gun
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_bot_arms.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "gen3/angles.hpp"
#include "gen3/figure.hpp"
#include "shooterbots/throw_pick.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_choice.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_mounted_gun.hpp"

namespace shooters_edge::server {

namespace {

// How it holds a lit grenade: until little enough of the fuse is left to run from, and near its end
// whatever it aims at.
constexpr ge::shooterbots::ThrowHeld kLit{.suits = 2.3f, .last = 0.9f};
constexpr int32_t kLetsGoAt = 2300;  // the same (ms)

RtcwTrace line(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  return ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                               gc::rtcw_mask_shot(false));
}

// The best throw found for its toss, with `burns_ms` of fuse left as it leaves the hand.
void aim_toss(RtcwBotTurn& t, const gc::RtcwCharge& charge, int32_t burns_ms) {
  static constexpr std::array<float, 10> kPitches{35, 20, 10, 2, -6, -14, -22, -30, -38, -46};
  constexpr float kNear = 0.55f, kSmokeNear = 260, kOff = 6;
  constexpr float kMates = 0.1f, kSelf = 0.15f;  // of the reach: how far out of it its own must be
  RtcwBotToss& x = t.bot.toss;
  const bool smoke = charge.weapon == gc::kRtcwMpWeaponSmokeGrenade;
  const float yaw = ge::gen3::to_angles(x.at - t.eye).y;
  std::vector<sh::Vec3f> mates;
  for (int32_t n = 0; n < int32_t(t.r.seats.size()); ++n)
    if (n != t.slot && t.r.seats[size_t(n)].team == t.team && rtcw_bot_stands(t.r, n))
      mates.push_back(t.r.game.ents[size_t(n)].r.origin);
  ge::shooterbots::ThrowAsk ask{.from = t.eye, .self = t.origin, .target = x.at, .mates = mates};
  ask.lead_most = 0;
  ask.blast = charge.reach;
  ask.self_spare = charge.reach * kSelf;
  ask.mate_spare = charge.reach * kMates;
  ask.worth_within = smoke ? kSmokeNear : charge.reach * kNear;
  ask.per_second = 0;
  ask.pitches = kPitches;
  ask.fuse = float(burns_ms) / 1000;
  ask.finer = 0;
  ask.nearest_only = true;
  ask.fly = [&](sh::Vec3f view, float) {
    const RtcwMissileEnd end =
        rtcw_missile_foresee(t.r.game, rtcw_match_throw(t.r, t.slot, charge, {view.x, yaw, 0}),
                             t.now, t.now + burns_ms, RtcwForesee::kBurst);
    return ge::shooterbots::ThrowFlight{.bursts = end.bursts, .at = end.at};
  };
  if (!smoke)
    ask.clear = [&](sh::Vec3f burst, sh::Vec3f to) {
      const RtcwTrace between = line(t.r, burst + sh::Vec3f{0, 0, kOff}, to, gc::kRtcwEntityNone);
      return between.fraction == 1 || between.entity == x.entity;
    };
  const ge::shooterbots::ThrowPick pick = ge::shooterbots::pick_throw(ask);
  x.lands = bool(pick);
  if (pick.flight.bursts) x.view = {pick.angles.x, yaw, 0};
}

bool turned_to(const RtcwBotTurn& t, sh::Vec3f view) {
  constexpr float kWithin = 2;
  return std::abs(ge::gen3::angle_apart(t.ps.view_angles[0], view.x)) < kWithin &&
         std::abs(ge::gen3::angle_apart(t.ps.view_angles[1], view.y)) < kWithin;
}

// With another game's weapons worn: the one it holds with the hardest blast, 0 for none.
int32_t worn_blaster(const RtcwBotTurn& t, const gc::RtcwWorn& worn) {
  constexpr int32_t kGuns = 32;
  int32_t best = 0, most = 0;
  for (int32_t w = 1; w < kGuns; ++w) {
    const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(&worn, w);
    if (arm == nullptr || arm->charge.blast <= most || !rtcw_bot_carries(t.ps, w)) continue;
    if (gc::rtcw_worn_rounds(t.ps, w, gc::RtcwRelease::kMulti) < arm->cost) continue;
    most = arm->charge.blast;
    best = w;
  }
  return best;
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
  // Another game's grenades leave a gun like any other.
  if (gc::rtcw_worn(t.r.set.wear, t.r.set.release) != nullptr) return;
  const int32_t grenade = rtcw_bot_grenade(t.ps);
  if (grenade == 0 || away < kNearest || away > kFarthest) return;
  if (ge::core::next(t.bots.dice) > kOften) return;
  begin_toss(t, grenade, b.enemy, at);
  b.next_toss_ms = t.now + kRestMs;
}

void rtcw_bot_clears(RtcwBotTurn& t) {
  const RtcwBotGoal& g = t.bot.goal;
  if (const gc::RtcwWorn* worn = gc::rtcw_worn(t.r.set.wear, t.r.set.release); worn != nullptr) {
    const int32_t gun = worn_blaster(t, *worn);
    if (gun == 0) return rtcw_bot_gives_up(t);
    t.weapon = gun;
    t.looks_at = gc::rtcw_worn_aim(*gc::rtcw_worn_arm(worn, gun), t.eye, g.middle, {});
    t.exactly = true;
    t.fires = t.ps.weapon == gun && turned_to(t, ge::gen3::to_angles(*t.looks_at - t.eye));
    return;
  }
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
  constexpr int32_t kAimsEachMs = 100, kWholeMs = 4000;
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
  const bool aimed = turned_to(t, x.view), good = x.lands && aimed;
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
    t.fires = !ge::shooterbots::throw_let_go(kLit, float(left) / 1000, x.lands, aimed);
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
