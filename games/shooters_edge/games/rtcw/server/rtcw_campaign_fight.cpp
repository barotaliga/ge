// Return to Castle Wolfenstein's character fight over the game (rtcw_campaign_fight.hpp).
//
// ge:summary Return to Castle Wolfenstein's character fight over the game: start, stand, chase
// ge:keywords rtcw cast battle battle-start battle-chase attack reload weapon-choice
// ge:skill shooter
// ge:test tests/rtcw_campaign_fight_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"

#include <algorithm>
#include <array>

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_company.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_cover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_grenade.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_roll.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

namespace act = ge::gen3::botact;
using A = gc::RtcwCastAttribute;
using S = gc::RtcwCastState;

int32_t health_of(const RtcwGame& game, int32_t slot) {
  return game.clients[static_cast<size_t>(slot)].stats[gc::kRtcwStatHealth];
}

// Between `least` and `least + spread` (exclusive) ms from now.
int32_t soon(const RtcwThinker& t, int32_t least, int32_t spread) {
  return t.now() + least + ge::core::int_in(t.c.rng, 0, spread - 1);
}

float yaw_off(const RtcwThinker& t) {
  constexpr float kFull = ge::gen3::kTurn;
  float off = t.drive().ideal.y - t.drive().view.y;
  while (off > kFull / 2) off -= kFull;
  while (off < -kFull / 2) off += kFull;
  return off < 0 ? -off : off;
}

const RtcwWatchBody& body_of(const RtcwThinker& t, int32_t slot) {
  return t.ear.bodies[static_cast<size_t>(slot)];
}

float enemy_away(const RtcwThinker& t, int32_t enemy) {
  return sh::length(body_of(t, enemy).body.origin - t.origin());
}

// Whether the character's own box, thinned to the front, runs into nothing before its enemy.
bool body_clear(const RtcwThinker& t, int32_t enemy) {
  if (t.game.space == nullptr) return true;
  const gc::RtcwPlayerState& ps = t.ps();
  const RtcwTrace tr =
      ge::gen3::space_trace(*t.game.space, t.game.ents.data(), t.origin(),
                            {0, ps.mins[1], ps.mins[2]}, {ps.maxs[0], ps.maxs[1], ps.maxs[2]},
                            body_of(t, enemy).body.origin, t.slot, gc::kRtcwMaskPlayerSolid);
  return tr.fraction == 1 || tr.entity == enemy;
}

RtcwArmsNow arms_now(const RtcwThinker& t, int32_t enemy) {
  RtcwArmsNow a;
  a.now = t.now();
  a.character = t.cast.setup.character;
  if (enemy >= 0) {
    a.enemy_away = enemy_away(t, enemy);
    a.enemy_half = body_of(t, enemy).body.maxs.x;
    a.enemy_missed_at = t.seen(enemy).missed_at;
    // only its script has it hold a grenade to fight with
    if (const int32_t w = t.arms().weapon; rtcw_cast_grenade(w) || w == gc::kRtcwWeaponDynamite)
      a.throw_safe = rtcw_campaign_throw_safe(t, w, enemy);
  }
  if (a.character != gc::RtcwCastCharacter::kLoper) return a;
  const RtcwBotWorld& w = t.bots();
  a.pursuing = w.aas != nullptr && rtcw_cast_point_area(*w.aas, t.origin()) != 0 &&
               sh::length({t.ps().velocity[0], t.ps().velocity[1], t.ps().velocity[2]}) > 1;
  a.enemy_clear = enemy < 0 || body_clear(t, enemy);
  return a;
}

enum class Choice : uint8_t { kPlain, kSpecial };
void choose(const RtcwThinker& t, Choice which) {
  rtcw_campaign_choose(t, which == Choice::kSpecial);
}

float weapon_range(const RtcwThinker& t, int32_t enemy) {
  return rtcw_cast_arms_range(t.arms(), t.ps(), arms_now(t, enemy), t.arms().weapon);
}

RtcwFighter fighter(const RtcwThinker& t, int32_t enemy) {
  constexpr float kHardest = 3;
  RtcwFighter f;
  f.ps = &t.ps();
  f.attributes = &t.cast.setup.attributes;
  f.fight = &t.fight();
  f.weapon = t.arms().weapon;
  f.slot = t.slot;
  f.now = t.now();
  f.own_seen_at = t.seen(t.slot).seen_at;
  f.flags = t.cast.setup.flags;
  f.skill = static_cast<float>(t.game.skill) / kHardest;
  f.character = t.cast.setup.character;
  f.large = t.cast.world == 1;
  f.in_water = t.c.depths[t.at()] > 0;
  f.led = rtcw_campaign_led(t);
  if (enemy < 0) return f;
  f.enemy = &body_of(t, enemy);
  f.seen = &t.seen(enemy);
  f.enemy_pain_at = t.c.fights[static_cast<size_t>(enemy)].pain_at;
  f.enemy_armed = t.game.clients[static_cast<size_t>(enemy)].weapon != 0;
  return f;
}

// Whether a shot `from` there would hit.
bool hits(const RtcwThinker& t, int32_t enemy, const RtcwHitFrom& from) {
  if (t.game.space == nullptr) return false;
  RtcwHitWorld w;
  w.ctx = &t;
  w.box = [](const void* ctx, sh::Vec3f a, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f b,
             int32_t pass, int32_t mask) {
    const RtcwGame& g = static_cast<const RtcwThinker*>(ctx)->game;
    return ge::gen3::space_trace(*g.space, g.ents.data(), a, mins, maxs, b, pass, mask);
  };
  w.joined = [](const void* ctx, sh::Vec3f a, sh::Vec3f b) {
    return rtcw_sees(static_cast<const RtcwThinker*>(ctx)->game.sight, a, b);
  };
  w.live_prop = [](const void* ctx, int32_t entity) {
    return rtcw_campaign_live_prop(static_cast<const RtcwThinker*>(ctx)->game, entity);
  };
  w.own_side = [](const void* ctx, int32_t entity) {
    const auto& me = *static_cast<const RtcwThinker*>(ctx);
    return entity < kRtcwWatchSlots &&
           rtcw_cast_same_side(me.ps().team, body_of(me, entity).team,
                               (me.seen(entity).marks & kRtcwSeenEnemy) != 0);
  };
  return rtcw_cast_can_hit(fighter(t, enemy), from, w);
}
// The same with its own weapon from `at`, standing or crouched as `view_height` says.
bool hits_at(const RtcwThinker& t, int32_t enemy, sh::Vec3f at, float view_height) {
  return hits(t, enemy,
              {.origin = at, .view_height = view_height, .range = weapon_range(t, enemy)});
}
bool hits_from(const RtcwThinker& t, int32_t enemy, float view_height) {
  return hits_at(t, enemy, t.origin(), view_height);
}

// The way its hands were told to go this frame.
bool told_to_move(const RtcwThinker& t) {
  const RtcwBotWorld& w = t.bots();
  if (w.lib == nullptr) return false;
  const ge::gen3::BotHands& h = w.lib->hands[t.at()];
  constexpr int32_t kWays = act::kForward | act::kBack | act::kLeft | act::kRight;
  return h.speed != 0 || (h.actions & kWays) != 0;
}

// One that fights crouched stays down a second at a time, once a second into what it does.
void stay_down(const RtcwThinker& t) {
  constexpr int32_t kDownMs = 1000;
  RtcwFight& f = t.fight();
  if (f.crouch_until > t.now() || t.think().changed_at < t.now() - kDownMs)
    f.crouch_until = t.now() + kDownMs;
}

// Its enemy seen directly, long enough to act on.
bool sees_enemy(const RtcwThinker& t) { return rtcw_campaign_aware(t, t.mood().enemy, true); }

int32_t aside_until(const RtcwThinker& t) { return t.c.blocks[t.at()].aside_until; }

// Too near where its enemy is, it looks for somewhere aside, a moment after the last time.
void give_room(const RtcwThinker& t) {
  constexpr float kNear = 100;
  constexpr int32_t kRestMs = 500, kSpreadMs = 300;
  if (aside_until(t) >= t.now() - kRestMs + ge::core::int_in(t.c.rng, 0, kSpreadMs - 1)) return;
  if (sh::length(t.seen(t.mood().enemy).direct_pos - t.origin()) >= kNear) return;
  const bool found =
      rtcw_campaign_ask_aside(t.game, t.c, t.ear.bodies, t.slot, RtcwAside::kAnywhere);
  t.c.blocks[t.at()].aside_until = found ? t.now() + kRestMs : t.now() - 1;
}

// Whether where its enemy was last seen is a place characters keep out of.
bool forbidden(const RtcwThinker& t, sh::Vec3f at) {
  if (t.game.space == nullptr) return false;
  constexpr int32_t kKeepOut = gc::kRtcwDoNotEnter | gc::kRtcwDoNotEnterLarge;
  return (ge::gen3::space_point_contents(*t.game.space, t.game.ents.data(), at, t.mood().enemy) &
          kKeepOut) != 0;
}

bool holds_gun(const RtcwThinker& t) {
  const int32_t held = t.arms().weapon;
  return held >= gc::kRtcwWeaponLuger && held <= gc::kRtcwWeaponAkimbo;
}

// With a leader it goes only to places by it to attack from: false when it goes back to it.
bool pursue_in_company(const RtcwThinker& t) {
  constexpr float kTactical = 0.1F;
  if (t.bots().lib == nullptr || !holds_gun(t) || t.attribute(A::kTactical) < kTactical)
    return true;
  return rtcw_campaign_move_aside(t) || rtcw_campaign_to_attack_spot(t) ||
         !rtcw_campaign_catches_up(t);
}

// Its way towards its enemy this frame: false when there is none.
bool pursue(const RtcwThinker& t, sh::Vec3f to) {
  constexpr float kTactical = 0.1F;
  const int32_t enemy = t.mood().enemy;
  RtcwBotWorld& w = t.bots();
  if (w.lib == nullptr) return true;
  if (sees_enemy(t) &&
      rtcw_campaign_run_at(t.game, t.c, t.slot, rtcw_campaign_hands_of(t.game, t.c, t.cast, t.slot),
                           enemy, w.lib->hands[t.at()]))
    return true;
  if (holds_gun(t) && t.attribute(A::kTactical) >= kTactical &&
      (rtcw_campaign_move_aside(t) || rtcw_campaign_to_attack_spot(t)))
    return true;
  RtcwMoveGoal goal;
  goal.at = to;
  goal.entity = enemy;
  goal.area = rtcw_cast_goal_area(
      *w.aas, enemy > 0 ? &t.c.moves[static_cast<size_t>(enemy)] : nullptr, t.now(), to);
  return rtcw_campaign_move_over_map(t, goal);
}

// The pace of its way with `left` to go: slower near the end, and at the start of a chase.
void pace_pursuit(const RtcwThinker& t, float left, float reach) {
  constexpr float kFastRunner = 170, kStartPace = 0.5F;
  constexpr int32_t kStartMs = 300;
  const RtcwSpeeds speeds{t.attribute(A::kRunningSpeed), t.attribute(A::kWalkingSpeed),
                          t.attribute(A::kCrouchingSpeed)};
  float& pace = t.think().pace;
  pace = rtcw_cast_pace_for_distance(t.think().stride, t.fight().crouch_until > t.now(), left,
                                     reach, speeds);
  const int32_t since = t.now() - t.fight().chase_began;
  if (since >= kStartMs || speeds.run <= kFastRunner || t.arms().weapon == gc::kRtcwWeaponGauntlet)
    return;
  const float share = static_cast<float>(since) / static_cast<float>(kStartMs);
  pace = std::min(pace, kStartPace + (1 - kStartPace) * share);
}

// Whether the enemy, from where it was last seen, would see the character at `at`.
bool seen_at(const RtcwThinker& t, sh::Vec3f at) {
  const int32_t enemy = t.mood().enemy;
  return rtcw_campaign_sees_from(t, {enemy, t.seen(enemy).seen_pos}, {t.slot, at});
}

// It gives way to its enemy, hiding a while: false when it does not, or there is nowhere to.
bool gives_way(const RtcwThinker& t) {
  constexpr int32_t kOutMs = 2000, kOutSpreadMs = 3000;
  return rtcw_cast_retreats(fighter(t, t.mood().enemy), t.c.rng) &&
         rtcw_campaign_hide(t, t.seen(t.mood().enemy).seen_pos, kOutMs, kOutSpreadMs);
}

// Unable to hit its enemy from where it stands: true when it leaves its place. A sly one hides,
// for the enemy that dodged out of sight to come back to nobody; one that does not dare to chase
// hides longer; any other goes after it. One on its way to a spot to attack from has a while.
bool loses_sight(const RtcwThinker& t) {
  constexpr int32_t kSpotMostMs = 3000, kSpotMs = 2000, kSpotSpreadMs = 1000;
  constexpr int32_t kSlyMs = 2000, kSlySpreadMs = 4000, kAfraidMs = 4000, kAfraidSpreadMs = 2000;
  constexpr float kSly = 0.3F, kSlyWeight = 0.5F;
  if (int32_t& spot = t.cover().spot_until; spot > t.now()) {
    if (spot > t.now() + kSpotMostMs) spot = soon(t, kSpotMs, kSpotSpreadMs);
    return false;
  }
  if (rtcw_campaign_led(t)) {
    rtcw_campaign_go_after(t);
    return true;
  }
  const RtcwFighter f = fighter(t, t.mood().enemy);
  const sh::Vec3f last = t.seen(t.mood().enemy).direct_pos;
  const float bold = t.attribute(A::kAggression), tactical = t.attribute(A::kTactical);
  const bool rested = t.fight().cover_at < t.now();
  if (tactical > kSly && bold < 1 &&
      bold < static_cast<float>(ge::core::next(t.c.rng)) + kSlyWeight * tactical && rested &&
      rtcw_campaign_hide(t, last, kSlyMs, kSlySpreadMs))
    return true;
  if (!rtcw_cast_chases(f) && rested && rtcw_cast_hides(f, false) &&
      rtcw_campaign_hide(t, last, kAfraidMs, kAfraidSpreadMs))
    return true;
  if (rtcw_campaign_flushes(t, RtcwFlushFrom::kLosing)) return true;
  rtcw_campaign_go_after(t);
  return true;
}

// Where its enemy was last seen and is no longer: hunted, unless someone did so within 5 seconds.
void lost_there(const RtcwThinker& t) {
  constexpr int32_t kHuntedMs = 5000;
  const int32_t enemy = t.mood().enemy;
  int32_t& hunted = t.c.covers[static_cast<size_t>(enemy)].hunted_at;
  if (hunted >= t.now() - kHuntedMs) return rtcw_campaign_ambush_from(t, t.seen(enemy).direct_pos);
  hunted = t.now();
  rtcw_campaign_hunt_start(t);
}

// With no way to its enemy it waits in ambush, true; one off its bot map does not.
bool no_way(const RtcwThinker& t) {
  if (!rtcw_campaign_find_cover(t, t.mood().enemy, t.seen(t.mood().enemy).direct_pos)) {
    // a loper leaps out of where it is
    if (t.cast.setup.character == gc::RtcwCastCharacter::kLoper)
      t.arms().fired_at[gc::kRtcwWeaponMonsterAttack2] = 0;
    const RtcwBotWorld& w = t.bots();
    if (w.aas == nullptr || rtcw_cast_point_area(*w.aas, t.origin()) == 0) return false;
    t.cover().place = t.origin();
    t.cover().has_place = true;
  }
  rtcw_campaign_ambush_start(t, t.origin());
  return true;
}

// What its next steps bring: in reach of a blow it strikes, about to come into sight it rises,
// hurries and aims.
void foresee(const RtcwThinker& t) {
  constexpr int32_t kBlowAheadMs = 500;
  constexpr float kTactical = 0.1F, kUpright = 120, kAimsOver = 140, kHurry = 1.2F;
  const bool blow = t.arms().weapon == gc::kRtcwWeaponGauntlet;
  const int32_t enemy = t.mood().enemy;
  const RtcwPredict next =
      rtcw_campaign_carry_on(t.game, t.c, t.slot, blow ? kBlowAheadMs : kRtcwEvadesAheadMs, enemy);
  if (blow) {
    if (next.stop != RtcwRunStop::kReached) return;
    rtcw_campaign_aim(t);
    t.fight().attacks = true;
    return;
  }
  if (rtcw_campaign_rolls_in(t, next) ||
      rtcw_campaign_tumbles(t, next, t.seen(enemy).seen_pos) != RtcwTumble::kNo)
    return;
  if (t.marked(gc::kRtcwCastWalksForward) || aside_until(t) >= t.now() ||
      t.attribute(A::kTactical) <= kTactical || enemy_away(t, enemy) >= weapon_range(t, enemy) ||
      !seen_at(t, next.end))
    return;
  const float run = t.attribute(A::kRunningSpeed);
  t.fight().crouch_until = 0;
  const gc::RtcwPlayerState& ps = t.ps();
  if (static_cast<float>(ps.view_height) > ps.crouch_view_height && run * t.think().pace > kUpright)
    t.think().pace = kHurry;
  if (run > kAimsOver) rtcw_campaign_aim(t);
}

bool a_guest(const RtcwThinker& t) { return t.c.guests[t.at()].guest != 0; }

// The clip in its hands lacks a shot's rounds.
bool clip_empty(const RtcwThinker& t) {
  const gc::RtcwPlayerState& ps = t.ps();
  return ps.weapon_state != gc::kRtcwSpHandsReloading &&
         ps.ammo_clip[gc::rtcw_sp_clip_slot(ps.weapon)] < gc::rtcw_sp_weapon(ps.weapon).uses;
}

}  // namespace

int32_t rtcw_campaign_better_enemy(const RtcwThinker& t, const RtcwLook& look) {
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t e = look.who[static_cast<size_t>(i)];
    if (e != t.mood().enemy && rtcw_campaign_can_hit(t, e)) return e;
  }
  return -1;
}

bool rtcw_campaign_takes_shot(const RtcwThinker& t, const RtcwLook& look) {
  if (look.out != RtcwLookOut::kEnemies) return false;
  t.mood().enemy = look.who[0];
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t e = look.who[static_cast<size_t>(i)];
    if (!rtcw_campaign_can_hit(t, e) && !rtcw_campaign_can_hit(rtcw_campaign_other(t, e), t.slot))
      continue;
    t.mood().enemy = e;
    return true;
  }
  return false;
}

void rtcw_campaign_choose(const RtcwThinker& t, bool special) {
  rtcw_cast_arms_choose(t.arms(), t.ps(), arms_now(t, t.mood().enemy), special);
}

bool rtcw_campaign_armed(const RtcwThinker& t) {
  const int32_t weapon = t.arms().weapon;
  return rtcw_cast_arms_loaded(t.ps(), weapon) &&
         rtcw_cast_arms_usable(t.arms(), arms_now(t, t.mood().enemy), weapon);
}

bool rtcw_campaign_stands(const RtcwThinker& t) {
  return rtcw_cast_stands(fighter(t, t.mood().enemy));
}

bool rtcw_campaign_chases(const RtcwThinker& t) {
  return rtcw_cast_chases(fighter(t, t.mood().enemy));
}

void rtcw_campaign_turn_to(const RtcwThinker& t, RtcwCastFunc func) {
  t.think().func = func;
  rtcw_cast_turned(t.think(), t.c.moves[t.at()], t.now());
}

bool rtcw_campaign_aware(const RtcwThinker& t, int32_t of, bool direct) {
  return rtcw_cast_aware(t.seen(of), t.attribute(A::kReactionTime), t.mood().attack_count,
                         enemy_away(t, of), t.now(), direct);
}

bool rtcw_campaign_sees_from(const RtcwThinker& t, RtcwWho viewer, RtcwWho seen) {
  if (t.game.space == nullptr) return false;
  RtcwSightBody from, to = body_of(t, seen.slot).body;
  if (viewer.slot < kRtcwWatchSlots)
    from = body_of(t, viewer.slot).body;
  else
    from.number = viewer.slot;
  from.origin = viewer.at;
  to.origin = seen.at;
  if (seen.top != 0) to.maxs.z = seen.top;
  return rtcw_sight_lines(rtcw_campaign_sight(t.game), from, to, false);
}

bool rtcw_campaign_hits_from(const RtcwThinker& t, int32_t enemy, sh::Vec3f at, float view_height) {
  return hits_at(t, enemy, at, view_height);
}

RtcwThinker rtcw_campaign_other(const RtcwThinker& t, int32_t slot) {
  // the player answers as a character with no attributes, holding what is in its hands
  static const RtcwCampaignCast kPlayer;
  const int32_t cast = t.c.cast_in[static_cast<size_t>(slot)];
  const RtcwThinker it{t.game, t.c, cast < 0 ? kPlayer : t.c.casts[static_cast<size_t>(cast)], slot,
                       t.ear};
  if (cast < 0) it.arms().weapon = it.ps().weapon;
  return it;
}

bool rtcw_campaign_can_hit(const RtcwThinker& t, int32_t enemy) {
  RtcwFight& f = t.fight();
  if (f.hit_at != t.now() || f.hit_enemy != enemy || f.hit_weapon != t.arms().weapon) {
    f.hit = hits_from(t, enemy, static_cast<float>(t.ps().view_height));
    f.hit_at = t.now();
    f.hit_enemy = enemy;
    f.hit_weapon = t.arms().weapon;
  }
  return f.hit;
}

bool rtcw_campaign_gun_hits(const RtcwThinker& t, const RtcwGunPost& gun, int32_t enemy,
                            bool through) {
  return hits(t, enemy,
              {.origin = t.game.ents[static_cast<size_t>(gun.entity)].r.origin,
               .range = gc::kRtcwShotReach,
               .stands_on = gun.base >= 0 ? gun.base : t.slot,
               .through = through});
}

void rtcw_campaign_go_after(const RtcwThinker& t) {
  constexpr float kCrouches = 0.1F;
  constexpr int32_t kCoverMs = 1500, kCoverSpreadMs = 500;
  RtcwFight& f = t.fight();
  f.chase_began = t.now();
  f.crouches = t.attribute(A::kAttackCrouch) > kCrouches;
  if (f.cover_at > t.now()) f.cover_at = soon(t, kCoverMs, kCoverSpreadMs);
  rtcw_campaign_turn_to(t, RtcwCastFunc::kBattleChase);
}

bool rtcw_campaign_holds_ground(const RtcwThinker& t) {
  const int32_t e = t.mood().enemy;
  if (e < 0) return false;
  if (rtcw_campaign_can_hit(t, e)) return true;
  const RtcwThinker it = rtcw_campaign_other(t, e);
  return !rtcw_campaign_aware(it, t.slot, false) && !rtcw_campaign_can_hit(it, t.slot);
}

bool rtcw_campaign_aim(const RtcwThinker& t) {
  constexpr int32_t kNearlyFreeMs = 500;  // it takes aim this long before its script lets it fire
  const RtcwMood& m = t.mood();
  if (m.enemy < 0 || m.hold_fire_until >= t.now() ||
      m.script_hold_fire_until >= t.now() + kNearlyFreeMs)
    return false;
  t.drive().ideal = rtcw_cast_aim(fighter(t, m.enemy));
  return true;
}

void rtcw_campaign_attack(const RtcwThinker& t) {
  if (a_guest(t)) {
    rtcw_campaign_guest_attacks(t);
    return;
  }
  constexpr int32_t kKickMs = 200, kDuckMs = 2000;
  const RtcwMood& m = t.mood();
  const int32_t now = t.now();
  if (m.enemy < 0 || health_of(t.game, m.enemy) <= 0 ||
      std::max(m.script_hold_fire_until, m.hold_fire_until) >= now)
    return;
  choose(t, Choice::kPlain);
  const int32_t weapon = t.arms().weapon;
  if (weapon == 0 || rtcw_cast_grenade(weapon)) return;
  const bool pinned = t.c.holds[t.at()].still_until >= now;
  if (rtcw_cast_fired_still(weapon)) {
    if (t.ps().weapon_time > kKickMs) {
      t.think().pace = 0;
      rtcw_campaign_aim(t);
    }
    if (!pinned && told_to_move(t)) return;
  }
  const bool hits = rtcw_campaign_can_hit(t, m.enemy);
  // one that only walks forward looks where it goes until it can hit
  if (hits || !t.marked(gc::kRtcwCastWalksForward)) rtcw_campaign_aim(t);
  RtcwFight& f = t.fight();
  if (hits) {
    f.attacks = rtcw_cast_trigger(f, fighter(t, m.enemy), t.c.rng);
  } else if (pinned && t.attribute(A::kAttackCrouch) != 0) {
    const bool standing_helps = hits_from(t, m.enemy, t.ps().stand_view_height);
    f.crouch_until = standing_helps ? 0 : now + kDuckMs;
  }
}

void rtcw_campaign_idle_reload(const RtcwThinker& t) {
  constexpr float kFull = 0.75F;
  const gc::RtcwPlayerState& ps = t.ps();
  if (t.fight().no_reload_until >= t.now()) return;
  if (t.marked(gc::kRtcwCastNoReload) || ps.ammo[gc::rtcw_sp_ammo_slot(ps.weapon)] == 0) return;
  const auto enough =
      static_cast<int32_t>(kFull * static_cast<float>(gc::rtcw_sp_weapon(ps.weapon).clip_most));
  if (ps.ammo_clip[gc::rtcw_sp_clip_slot(ps.weapon)] < enough) t.fight().reloads = true;
}

bool rtcw_campaign_battle_start(const RtcwThinker& t) {
  constexpr int32_t kCoverMs = 300, kCoverSpreadMs = 2000;
  constexpr float kFacing = 10, kCrouchSpread = 3;
  RtcwMood& m = t.mood();
  RtcwFight& f = t.fight();
  if (m.enemy < 0) return false;
  ge::gen3::bot_reset_avoid_ways(t.c.moves[t.at()].ms);
  const auto bold =
      static_cast<int32_t>(static_cast<float>(kCoverSpreadMs) * t.attribute(A::kAggression));
  f.cover_at = soon(t, kCoverMs, kCoverSpreadMs + bold);
  const auto drawn = static_cast<float>(ge::core::next(t.c.rng));
  f.crouches = drawn * kCrouchSpread + 1 < t.attribute(A::kAttackCrouch) &&
               hits_from(t, m.enemy, t.ps().crouch_view_height);
  if (!f.crouches) f.crouch_until = 0;
  m.last_enemy = m.enemy;
  ++m.attack_count;
  rtcw_cast_arms_stock(t.ps());
  if (a_guest(t)) {
    rtcw_campaign_go_after(t);
    return true;
  }

  const bool facing = yaw_off(t) < kFacing;
  choose(t, facing ? Choice::kSpecial : Choice::kPlain);
  // Each round puts one monster's attack away, so there are no more rounds than attacks.
  constexpr int kMonsterAttacks = 3;
  for (int i = 0; facing && i < kMonsterAttacks; ++i) {
    const int32_t weapon = t.arms().weapon;
    if (!rtcw_cast_monster_attack(weapon)) break;
    const gc::RtcwCastAttack move = rtcw_cast_attack_of(t.cast.setup.character, weapon);
    if (move != gc::RtcwCastAttack::kNone) {
      if (!rtcw_campaign_can_hit(t, m.enemy)) {
        rtcw_campaign_go_after(t);
        return true;
      }
      if (rtcw_campaign_own_move_start(t, move)) return true;
    }
    t.arms().fired_at[static_cast<size_t>(weapon)] = t.now();
    choose(t, Choice::kPlain);
    if (t.arms().weapon == weapon) return false;
    choose(t, Choice::kSpecial);
  }
  if (rtcw_cast_monster_attack(t.arms().weapon)) return false;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kBattle);
  return true;
}

void rtcw_campaign_fight_or_idle(const RtcwThinker& t) {
  if (t.think().func != RtcwCastFunc::kBattle && rtcw_campaign_battle_start(t)) return;
  rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);
}

void rtcw_campaign_battle(const RtcwThinker& t) {
  constexpr int32_t kReadyMs = 100;
  if (rtcw_campaign_catches_up(t)) return;
  const RtcwMood& m = t.mood();
  if (t.mind().state < S::kCombat) t.ear.turn(t.ear.ctx, t.slot, S::kCombat);
  if (m.enemy < 0) return rtcw_campaign_fight_or_idle(t);
  if (a_guest(t)) return rtcw_campaign_go_after(t);
  const bool free = t.c.holds[t.at()].still_until < t.now();
  if (!rtcw_campaign_stands(t)) return rtcw_campaign_go_after(t);
  if (free && t.ps().weapon_time < kReadyMs && !rtcw_campaign_can_hit(t, m.enemy) && loses_sight(t))
    return;
  if (rtcw_campaign_flushes(t, RtcwFlushFrom::kBattle)) return;
  if (rtcw_campaign_move_aside(t))
    t.think().pace = t.attribute(A::kWalkingSpeed) / t.attribute(A::kRunningSpeed);
  else
    give_room(t);
  if (t.fight().crouches)
    stay_down(t);
  else
    t.fight().crouch_until = 0;
  if (free && gives_way(t)) return;
  if (t.attribute(A::kAggression) < 1 && rtcw_cast_in_aim(fighter(t, m.enemy)) &&
      rtcw_campaign_dodges(t))
    return;
  if (!clip_empty(t)) return rtcw_campaign_attack(t);
  if (rtcw_cast_arms_loaded(t.ps(), t.arms().weapon)) {
    t.fight().reloads = true;
    return;
  }
  choose(t, Choice::kPlain);
  if (t.arms().weapon == 0 || !rtcw_cast_arms_loaded(t.ps(), t.arms().weapon))
    rtcw_campaign_fight_or_idle(t);
}

void rtcw_campaign_battle_chase(const RtcwThinker& t) {
  constexpr float kReach = 32, kWaitsNear = 384;
  RtcwMood& m = t.mood();
  if (m.enemy < 0) return rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);
  const bool guest = a_guest(t);
  if (guest ? rtcw_campaign_guest_attacks(t) : gives_way(t)) return;
  if (t.fight().crouches) stay_down(t);
  // in its sight again: it stands and fights, or shoots as it goes
  choose(t, Choice::kSpecial);
  if (!guest && sees_enemy(t) && rtcw_campaign_can_hit(t, m.enemy) && aside_until(t) < t.now()) {
    if (!rtcw_cast_stands(fighter(t, m.enemy)))
      rtcw_campaign_attack(t);
    else if (rtcw_campaign_battle_start(t))
      return;
  }
  choose(t, Choice::kPlain);

  const sh::Vec3f to = t.seen(m.enemy).seen_pos;
  const float left = sh::length(to - t.origin());
  if (left < kReach) return lost_there(t);
  if (left < kWaitsNear && sees_enemy(t) && forbidden(t, to)) return;

  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out == RtcwLookOut::kQuery) return;
  if (look.out == RtcwLookOut::kInspect && rtcw_campaign_look_into(t, look)) return;
  if (look.out == RtcwLookOut::kEnemies) {
    choose(t, Choice::kSpecial);
    const int32_t other = rtcw_campaign_better_enemy(t, look);
    if (other >= 0) {
      m.enemy = other;
      rtcw_campaign_battle_start(t);
      return;
    }
    choose(t, Choice::kPlain);
  }
  if (!guest) rtcw_campaign_idle_reload(t);
  if (!guest && rtcw_campaign_flushes(t, RtcwFlushFrom::kChase)) return;
  if (rtcw_campaign_led(t)) {
    if (!pursue_in_company(t)) return;
  } else if (!pursue(t, to) && no_way(t)) {
    return;
  }
  pace_pursuit(t, left, kReach);
  if (!guest) foresee(t);
}

void rtcw_campaign_mark_pain(const RtcwGame& game, RtcwCampaign& c, int32_t slot) {
  RtcwFight& f = c.fights[static_cast<size_t>(slot)];
  const int32_t health = health_of(game, slot);
  if (health < f.health_last) f.pain_at = game.level_time;
  f.health_last = health;
}

void rtcw_campaign_fight_begins(const RtcwThinker& t) {
  constexpr int32_t kQuietMs = 2000;
  RtcwMood& m = t.mood();
  RtcwFight& f = t.fight();
  if (m.enemy >= 0 && health_of(t.game, m.enemy) <= 0) m.enemy = -1;
  rtcw_campaign_mark_pain(t.game, t.c, t.slot);
  if (t.c.cries[t.at()].due) rtcw_campaign_cries(t);
  f.attacks = f.reloads = false;
  // shooting from where it stands it stands up, unless it fights crouched
  const gc::RtcwCommand& last = t.c.cast_commands[t.at()];
  const bool moved = last.forward_move != 0 || last.right_move != 0;
  const bool quiet = t.arms().last_fired_at < t.now() - kQuietMs;
  f.crouched = f.crouch_until >= t.now() && (moved || quiet || f.crouches);
  rtcw_cast_arms_stock(t.ps());
  const int32_t weapon = t.arms().weapon;
  if (!rtcw_cast_holds(t.ps(), weapon) || !rtcw_cast_arms_loaded(t.ps(), weapon))
    choose(t, Choice::kPlain);
}

void rtcw_campaign_fight_hands(const RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                               int32_t slot, ge::gen3::BotHands& hands, RtcwHandsOf& of) {
  // a skilled hand on a pistol fires in bursts of two seconds, and not at every chance
  constexpr int32_t kBurstMs = 2000, kSlotMs = 500;
  constexpr float kSkilled = 0.5F;
  const auto at = static_cast<size_t>(slot);
  const RtcwFight& f = c.fights[at];
  hands.weapon = c.arms[at].weapon;
  if (!f.attacks) return;
  hands.actions |= act::kAttack;
  const sh::Vec3f sway = rtcw_cast_sway(cast.setup.character, hands.weapon, game.level_time);
  hands.view = hands.view + sway;
  if (hands.weapon != gc::kRtcwWeaponLuger || game.clients[at].weapon_time == 0 ||
      cast.setup.attributes[static_cast<size_t>(A::kAttackSkill)] < kSkilled)
    return;
  const bool burst = ((game.level_time + slot * kSlotMs) / kBurstMs) % 2 != 0;
  of.pistol_skilled_hold = !burst && ge::core::int_in(c.rng, 0, game.skill) != 0;
}

void rtcw_campaign_fired(RtcwGame& game, RtcwCampaign& campaign, int32_t slot, int32_t weapon) {
  if (!game.single() || slot < 0 || slot >= kRtcwWatchSlots || weapon <= 0 ||
      weapon >= gc::kRtcwWeaponCount)
    return;
  RtcwArms& a = campaign.arms[static_cast<size_t>(slot)];
  a.last_fired_at = game.level_time;
  a.fired_at[static_cast<size_t>(weapon)] = game.level_time;
  const float* at = game.clients[static_cast<size_t>(slot)].origin;
  const float range = rtcw_cast_shot_noise(weapon);
  if (range > 0) rtcw_campaign_noise(game, campaign, {slot, {at[0], at[1], at[2]}, range, false});
  if (campaign.cast_in[static_cast<size_t>(slot)] >= 0)
    campaign.cries[static_cast<size_t>(slot)].due = true;
}

}  // namespace shooters_edge::server
