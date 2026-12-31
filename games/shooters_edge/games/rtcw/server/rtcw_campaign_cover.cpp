// A single player character out of its enemy's sight (rtcw_campaign_cover.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters taking cover, hunting and lying in ambush
// ge:keywords rtcw cast take-cover hide hiding-place hunt ambush attack-spot
// ge:skill shooter
// ge:test tests/rtcw_campaign_cover_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_cover.hpp"

#include <algorithm>
#include <array>

#include "gen3/angles.hpp"
#include "gen3/bot_spots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_company.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_roll.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;
using S = gc::RtcwCastState;

// A character crouches out of sight, and on a hunt, past this.
constexpr float kCrouches = 0.1F;

int32_t soon(const RtcwThinker& t, int32_t least, int32_t spread) {
  return t.now() + least + ge::core::int_in(t.c.rng, 0, spread - 1);
}

sh::Vec3f place_of(const RtcwThinker& t, int32_t slot) {
  return t.ear.bodies[static_cast<size_t>(slot)].body.origin;
}

// Whether the character standing at `at` would be seen by the client in `viewer` at `from`.
bool seen_there(const RtcwThinker& t, int32_t viewer, sh::Vec3f from, sh::Vec3f at) {
  return rtcw_campaign_sees_from(t, {viewer, from}, {t.slot, at});
}

// One hiding search's questions: whose sight it hides from, and the areas others are in.
struct Hiding {
  const RtcwThinker* t;
  int32_t from_slot;
  sh::Vec3f from;
  std::array<int32_t, kRtcwWatchSlots> areas{};

  static bool hidden(void* ctx, int32_t, sh::Vec3f floor) {
    const auto& h = *static_cast<const Hiding*>(ctx);
    return !seen_there(*h.t, h.from_slot, h.from, floor);
  }
  static bool taken(void* ctx, int32_t area, sh::Vec3f) {
    const auto& h = *static_cast<const Hiding*>(ctx);
    return std::find(h.areas.begin(), h.areas.end(), area) != h.areas.end();
  }
  static bool hits(void* ctx, int32_t, sh::Vec3f floor) {
    const auto& h = *static_cast<const Hiding*>(ctx);
    return rtcw_campaign_hits_from(*h.t, h.from_slot, floor, h.t->ps().stand_view_height);
  }
};

// Its enemy's sight or its weapon reaches the character.
bool threatens(const RtcwThinker& t, int32_t enemy) {
  const RtcwThinker it = rtcw_campaign_other(t, enemy);
  return rtcw_campaign_can_hit(it, t.slot) || rtcw_campaign_aware(it, t.slot, true);
}

// Where a run to a place gets, and whether it holds good.
struct PlaceRun {
  RtcwPredict next;
  bool good = false;
};

// Its run to its place this frame, `left` to go; the place is given up when the run is a bad one.
PlaceRun run_to_place(const RtcwThinker& t, float left, int32_t ahead_ms) {
  constexpr int32_t kStaysMs = 2000, kStaysSpreadMs = 2000;
  constexpr float kSlowsWithin = 64;
  RtcwCover& v = t.cover();
  t.fight().cover_at = soon(t, kStaysMs, kStaysSpreadMs);
  if (!rtcw_campaign_move_to(t, v.place, -1)) {
    ge::gen3::bot_reset_avoid_ways(t.c.moves[t.at()].ms);
    v.has_place = false;
  }
  if (t.c.moves[t.at()].blocked) v.has_place = false;
  const RtcwPredict next = rtcw_campaign_carry_on(t.game, t.c, t.slot, ahead_ms, -1);
  const bool bumps = next.touch_count > 0 && next.touch[0] < kRtcwGameClients;
  const bool good =
      !bumps && !rtcw_cast_closes_in(t.origin(), next.end, place_of(t, t.mood().enemy));
  if (!good)
    v.has_place = false;
  else if (left < kSlowsWithin)
    rtcw_campaign_slow_for(t, left, 0);
  return {next, good};
}

// What taking cover saw this frame.
struct Lookout {
  bool ends = false;    // its think is over
  bool shoots = false;  // someone to shoot at on its way
  bool found = false;   // anything at all
};

Lookout look_from_cover(const RtcwThinker& t) {
  constexpr float kThere = 12;
  constexpr int32_t kOutMs = 2000, kOutSpreadMs = 3000;
  Lookout out;
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  out.found = look.out != RtcwLookOut::kNothing;
  if (look.out != RtcwLookOut::kEnemies) {
    out.ends = rtcw_campaign_look_into(t, look);
    return out;
  }
  RtcwMood& m = t.mood();
  const float left = rtcw_cast_cover_left(t.cover(), t.origin());
  if (!rtcw_cast_arms_loaded(t.ps(), t.arms().weapon)) {
    rtcw_campaign_choose(t, false);
    if (left <= kThere && !rtcw_cast_arms_loaded(t.ps(), t.arms().weapon) &&
        rtcw_campaign_find_cover(t, m.enemy, t.seen(m.enemy).seen_pos))
      t.fight().cover_at = soon(t, kOutMs, kOutSpreadMs);
    return out;
  }
  m.enemy = look.who[0];
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t e = look.who[static_cast<size_t>(i)];
    if (!rtcw_campaign_can_hit(t, e) && !threatens(t, e)) continue;
    if (left <= kThere || t.marked(gc::kRtcwCastWalksForward)) {
      m.enemy = e;
      rtcw_campaign_battle_start(t);
      out.ends = true;
      return out;
    }
    out.shoots = true;
  }
  return out;
}

// Its place still hides it, or another one does.
bool stays_hidden(const RtcwThinker& t) {
  constexpr float kThere = 8;
  const RtcwCover& v = t.cover();
  const int32_t enemy = t.mood().enemy;
  const sh::Vec3f from = t.seen(enemy).seen_pos;
  const bool found_out = (v.has_place && seen_there(t, enemy, from, v.place)) ||
                         (rtcw_cast_cover_left(v, t.origin()) < kThere && threatens(t, enemy));
  return !found_out || rtcw_campaign_find_cover(t, enemy, from);
}

// Out of its enemy's sight already, and still as it goes on, it stays where it gets to.
void stop_early(const RtcwThinker& t, sh::Vec3f end) {
  RtcwCover& v = t.cover();
  const int32_t enemy = t.mood().enemy;
  const sh::Vec3f from = t.seen(enemy).direct_pos;
  if (v.settled || seen_there(t, enemy, from, end) || seen_there(t, enemy, from, t.origin()) ||
      rtcw_cast_point_area(*t.bots().aas, end) == 0)
    return;
  rtcw_campaign_take_place(t, end);
  v.settled = true;
}

// In its place: true when its think ends there.
bool sit_in_cover(const RtcwThinker& t, const Lookout& look) {
  constexpr int32_t kReadyMs = 100, kBusyMs = 1100, kDownMs = 1000;
  RtcwFight& f = t.fight();
  if (t.now() > f.cover_at) {
    rtcw_campaign_fight_or_idle(t);
    return true;
  }
  if (rtcw_campaign_move_aside(t)) t.cover().has_place = false;
  const int32_t enemy_busy = t.game.clients[static_cast<size_t>(t.mood().enemy)].weapon_delay;
  const bool chance = look.found && t.ps().weapon_delay < kReadyMs && enemy_busy > kBusyMs &&
                      rtcw_campaign_armed(t);
  if (look.shoots || chance) {
    rtcw_campaign_battle_start(t);
    return true;
  }
  if (rtcw_campaign_left_behind(t)) return false;  // it is up and off once its hiding is over
  if (t.cover().ducks || t.attribute(A::kAttackCrouch) > kCrouches)
    f.crouch_until = t.now() + kDownMs;
  return false;
}

// Shooting on its way, it had better stand and fight.
bool cover_fails(const RtcwThinker& t) {
  constexpr int32_t kGivesMs = 1000;
  const sh::Vec3f enemy = place_of(t, t.mood().enemy);
  const float* v = t.ps().velocity;
  if (rtcw_cast_runs_into(t.origin(), {v[0], v[1], v[2]}, enemy)) return true;
  return t.think().changed_at < t.now() - kGivesMs && t.cover().has_place &&
         seen_there(t, t.mood().enemy, enemy, t.cover().place);
}

// A character out of its enemy's sight long enough is only alert.
void calm_down(const RtcwThinker& t) {
  constexpr int32_t kFightMs = 8000;
  if (t.mind().state == S::kCombat && t.seen(t.mood().enemy).seen_at < t.now() - kFightMs)
    t.ear.turn(t.ear.ctx, t.slot, S::kAlert);
}

// Hunting, it shoots at the enemy it holds or turns to one in reach: true when its think ends.
bool hunt_looks(const RtcwThinker& t) {
  RtcwMood& m = t.mood();
  rtcw_campaign_choose(t, true);
  if (rtcw_campaign_aware(t, m.enemy, true) && rtcw_campaign_can_hit(t, m.enemy) &&
      t.c.blocks[t.at()].aside_until < t.now()) {
    if (!rtcw_campaign_stands(t))
      rtcw_campaign_attack(t);
    else if (rtcw_campaign_battle_start(t))
      return true;
    rtcw_campaign_choose(t, false);
    return false;
  }
  rtcw_campaign_choose(t, false);
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out == RtcwLookOut::kInspect && t.mind().state >= S::kCombat) return false;
  if (look.out != RtcwLookOut::kEnemies) return rtcw_campaign_look_into(t, look);
  if (!rtcw_cast_arms_loaded(t.ps(), t.ps().weapon)) return false;
  m.enemy = look.who[0];
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t e = look.who[static_cast<size_t>(i)];
    if (!rtcw_campaign_can_hit(t, e) && !rtcw_campaign_can_hit(rtcw_campaign_other(t, e), t.slot))
      continue;
    m.enemy = e;  // fought from the next frame on
    break;
  }
  return false;
}

// Whether an enemy the ambush found is fought now: one it sees and can hit, or, in its place, one
// that sees or can hit it.
bool springs(const RtcwThinker& t, int32_t e, bool there) {
  if (rtcw_campaign_aware(t, e, false) && rtcw_campaign_can_hit(t, e)) return true;
  return there &&
         (threatens(t, e) || rtcw_campaign_aware(rtcw_campaign_other(t, e), t.slot, false));
}

// What the ambush sees: true when it is over.
bool ambush_looks(const RtcwThinker& t, bool there) {
  constexpr int32_t kOutMs = 2000, kOutSpreadMs = 3000;
  RtcwMood& m = t.mood();
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out == RtcwLookOut::kInspect) {
    uint8_t& marks = t.mind().seen[static_cast<size_t>(look.who[0])].marks;
    marks = static_cast<uint8_t>((marks | kRtcwSeenInspected) & ~kRtcwSeenInspect);
  }
  if (look.out != RtcwLookOut::kEnemies) return false;
  if (!rtcw_cast_arms_loaded(t.ps(), t.arms().weapon)) {
    rtcw_campaign_choose(t, false);
    return !rtcw_cast_arms_loaded(t.ps(), t.arms().weapon) &&
           rtcw_campaign_hide(t, t.seen(m.enemy).seen_pos, kOutMs, kOutSpreadMs);
  }
  m.enemy = look.who[0];
  RtcwBotWorld& w = t.bots();
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t e = look.who[static_cast<size_t>(i)];
    if (springs(t, e, there)) {
      m.enemy = e;
      rtcw_campaign_battle_start(t);
      return true;
    }
    if (w.lib == nullptr || !rtcw_campaign_aware(t, e, false)) continue;
    const ge::gen3::BotHands kept = w.lib->hands[t.at()];
    if (rtcw_campaign_move_to(t, place_of(t, e), e)) {
      m.enemy = e;
      rtcw_campaign_go_after(t);
      return true;
    }
    w.lib->hands[t.at()] = kept;
  }
  return false;
}

// Nowhere hides it from the danger it runs from: the way off that takes it furthest from it, looked
// for now and then, its last place kept meanwhile.
bool gets_away(const RtcwThinker& t, int32_t from) {
  constexpr int32_t kRestMs = 750;
  RtcwDanger& d = t.c.dangers[t.at()];
  if (d.entity != from || d.until <= t.now()) return false;
  if (d.sidestep_at > t.now() - kRestMs) return true;
  sh::Vec3f at;
  if (!rtcw_campaign_way_off(t.game, t.c, t.ear.bodies, t.slot, at)) return false;
  rtcw_campaign_take_place(t, at);
  d.sidestep_at = t.now();
  return true;
}

// The place on its bot map that hides it from what stands in `from_slot` at `from`.
bool hides_on_map(const RtcwThinker& t, int32_t from_slot, sh::Vec3f from) {
  RtcwBotWorld& w = t.bots();
  if (w.lib == nullptr || w.routes == nullptr) return false;
  Hiding asks{&t, from_slot, from, {}};
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s) {
    const bool other = s != t.slot && t.ear.bodies[static_cast<size_t>(s)].in_use;
    asks.areas[static_cast<size_t>(s)] = other ? rtcw_cast_point_area(*w.aas, place_of(t, s)) : -1;
  }
  ge::gen3::BotHide hide;
  hide.self = t.origin();
  hide.enemy = from;
  hide.allowed = rtcw_cast_ways();
  hide.unseen = !seen_there(t, from_slot, from, t.origin());
  hide.hidden = {&Hiding::hidden, &asks};
  hide.taken = {&Hiding::taken, &asks};
  sh::Vec3f floor;
  if (ge::gen3::bot_hiding_area(*w.lib, *w.routes, hide, w.hide, floor) == 0) return false;
  rtcw_campaign_take_place(t, floor);
  return true;
}

}  // namespace

void rtcw_campaign_take_place(const RtcwThinker& t, sh::Vec3f at) {
  t.cover().place = at;
  t.cover().has_place = true;
}

bool rtcw_campaign_move_to(const RtcwThinker& t, sh::Vec3f at, int32_t entity) {
  RtcwBotWorld& w = t.bots();
  if (w.lib == nullptr) return false;
  RtcwMoveGoal goal;
  goal.at = at;
  goal.entity = entity;
  // Only a character leaves word of where it was last found: a marker or a charge has no slot.
  const bool body = entity > 0 && entity < kRtcwWatchSlots;
  goal.area = rtcw_cast_goal_area(*w.aas, body ? &t.c.moves[static_cast<size_t>(entity)] : nullptr,
                                  t.now(), at);
  return rtcw_campaign_move_over_map(t, goal);
}

void rtcw_campaign_slow_for(const RtcwThinker& t, float left, float reach) {
  t.think().pace =
      rtcw_cast_pace_for_distance(t.think().stride, t.fight().crouch_until > t.now(), left, reach,
                                  {t.attribute(A::kRunningSpeed), t.attribute(A::kWalkingSpeed),
                                   t.attribute(A::kCrouchingSpeed)});
}

bool rtcw_campaign_find_cover(const RtcwThinker& t, int32_t from_slot, sh::Vec3f from) {
  constexpr float kAboveCrouch = 4;
  RtcwCover& v = t.cover();
  v.ducks = false;
  if (t.c.holds[t.at()].still_until > t.now()) return false;
  const gc::RtcwPlayerState& ps = t.ps();
  if (from_slot < kRtcwWatchSlots && t.fight().crouch_until < t.now() &&
      rtcw_campaign_hits_from(t, from_slot, t.origin(), ps.stand_view_height) &&
      !rtcw_campaign_hits_from(t, from_slot, t.origin(), ps.crouch_view_height) &&
      !rtcw_campaign_sees_from(t, {from_slot, place_of(t, from_slot)},
                               {t.slot, t.origin(), ps.crouch_max_z + kAboveCrouch})) {
    rtcw_campaign_take_place(t, t.origin());
    v.ducks = true;
    return true;
  }
  return hides_on_map(t, from_slot, from) || gets_away(t, from_slot);
}

bool rtcw_campaign_hide(const RtcwThinker& t, sh::Vec3f from, int32_t least, int32_t spread) {
  if (!rtcw_campaign_find_cover(t, t.mood().enemy, from)) return false;
  t.fight().cover_at = soon(t, least, spread);
  rtcw_campaign_take_cover_start(t);
  return true;
}

void rtcw_campaign_take_cover_start(const RtcwThinker& t) {
  RtcwFight& f = t.fight();
  f.crouch_until = 0;
  f.crouches = !rtcw_cast_fired_still(t.arms().weapon) && t.attribute(A::kAttackCrouch) > kCrouches;
  t.cover().settled = false;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kTakeCover);
}

void rtcw_campaign_take_cover(const RtcwThinker& t) {
  constexpr float kThere = 8;
  constexpr int32_t kUprightMs = 2000, kDownMs = 1000;
  if (t.mood().enemy < 0) return rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);
  const Lookout look = look_from_cover(t);
  if (look.ends) return;
  if (!stays_hidden(t)) {
    rtcw_campaign_battle_start(t);
    return;
  }
  if (const float left = rtcw_cast_cover_left(t.cover(), t.origin()); left > kThere) {
    const sh::Vec3f to = t.cover().place;
    const PlaceRun run = run_to_place(t, left, kRtcwEvadesAheadMs);
    if (run.good && look.shoots && rtcw_campaign_dives(t, run.next)) return;
    if (t.bots().aas != nullptr) stop_early(t, run.next.end);
    if (rtcw_campaign_tumbles(t, run.next, to) == RtcwTumble::kGoes) return;
    if (t.cover().ducks || (t.fight().crouches && t.think().changed_at < t.now() - kUprightMs))
      t.fight().crouch_until = t.now() + kDownMs;
  } else if (sit_in_cover(t, look)) {
    return;
  }
  if (!look.shoots) {
    rtcw_campaign_aim(t);
    return rtcw_campaign_idle_reload(t);
  }
  if (cover_fails(t))
    rtcw_campaign_battle_start(t);
  else
    rtcw_campaign_attack(t);
}

void rtcw_campaign_hunt_start(const RtcwThinker& t) {
  rtcw_cast_hunt_start(t.cover());
  rtcw_campaign_turn_to(t, RtcwCastFunc::kHunt);
}

void rtcw_campaign_hunt(const RtcwThinker& t) {
  constexpr float kReach = 32;
  constexpr int32_t kDownMs = 1000;
  RtcwMood& m = t.mood();
  if (m.enemy < 0) return rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);
  if (hunt_looks(t)) return;
  calm_down(t);
  if (t.fight().crouches || t.attribute(A::kAttackCrouch) >= kCrouches)
    t.fight().crouch_until = t.now() + kDownMs;
  sh::Vec3f to;
  sh::Vec3f& ideal = t.drive().ideal;
  switch (rtcw_cast_hunt_step(t.cover(), t.seen(m.enemy), t.origin(), t.now(), to)) {
    case RtcwHuntStep::kAmbush:
      return rtcw_campaign_ambush_from(t, to);
    case RtcwHuntStep::kStay:
      if (const float yaw = rtcw_cast_hunt_turn(t.cover(), ideal.y, t.now(), t.c.rng);
          yaw != ideal.y)
        ideal = {0, yaw, ideal.z};
      break;
    case RtcwHuntStep::kGo:
      if (rtcw_campaign_led(t)) break;  // it does not leave its leader for a trail
      if (!rtcw_campaign_move_to(t, to, m.enemy))
        return rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);
      rtcw_campaign_slow_for(t, sh::length(to - t.origin()), kReach);
      break;
  }
  rtcw_campaign_idle_reload(t);
}

void rtcw_campaign_ambush_from(const RtcwThinker& t, sh::Vec3f from) {
  if (rtcw_campaign_find_cover(t, t.mood().enemy, from)) return rtcw_campaign_ambush_start(t, from);
  rtcw_campaign_take_place(t, t.origin());
  rtcw_campaign_ambush_start(t, t.origin());
}

void rtcw_campaign_ambush_start(const RtcwThinker& t, sh::Vec3f watch) {
  constexpr int32_t kDownMs = 1000;
  RtcwFight& f = t.fight();
  f.crouches = t.attribute(A::kAttackCrouch) > kCrouches;
  if (rtcw_cast_fired_still(t.arms().weapon))
    f.crouch_until = 0;  // it always runs there
  else if (f.crouch_until > t.now() + kDownMs || (f.crouches && f.crouch_until >= t.now()))
    f.crouch_until = t.now() + kDownMs;
  t.cover().watch = watch;
  t.cover().settled = false;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kAmbush);
}

void rtcw_campaign_ambush(const RtcwThinker& t) {
  constexpr float kThere = 8;
  constexpr int32_t kDownMs = 2000, kAheadMs = 800;
  RtcwMood& m = t.mood();
  RtcwCover& v = t.cover();
  if (m.enemy < 0) return rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);
  calm_down(t);
  if (v.ducks || t.attribute(A::kAttackCrouch) >= kCrouches)
    t.fight().crouch_until = t.now() + kDownMs;
  if (const RtcwSeen& s = t.seen(m.enemy); s.trail_count > 0)
    v.watch = s.trail[static_cast<size_t>(s.trail_count - 1)];
  const float left = rtcw_cast_cover_left(v, t.origin());
  if (ambush_looks(t, left <= kThere)) return;
  t.fight().cover_at = t.now() + 1000;
  if (left > kThere && t.c.blocks[t.at()].aside_until < t.now()) {
    const RtcwPredict next = run_to_place(t, left, kAheadMs).next;
    // about to lose sight of where its enemy would come from, it stays here
    if (!v.settled && (next.touch_count > 0 ||
                       !rtcw_campaign_sees_from(t, {t.slot, next.end}, {m.enemy, v.watch}))) {
      v.settled = true;
      rtcw_campaign_take_place(t, t.origin());
    }
  } else {
    rtcw_campaign_move_aside(t);
  }
  const float* speed = t.ps().velocity;
  const bool still = speed[0] == 0 && speed[1] == 0 && speed[2] == 0;
  if (still || !t.marked(gc::kRtcwCastWalksForward))
    t.drive().ideal = ge::gen3::to_angles(place_of(t, m.enemy) - t.origin());
  rtcw_campaign_idle_reload(t);
}

bool rtcw_campaign_to_attack_spot(const RtcwThinker& t) {
  constexpr int32_t kAgainMs = 500, kGoesMs = 2000, kRestMs = 12000;
  constexpr float kWithin = 512, kReached = 32;
  RtcwCover& v = t.cover();
  RtcwBotWorld& w = t.bots();
  const int32_t leader = t.c.company[t.at()].leader;
  if (w.lib == nullptr || w.routes == nullptr) return false;
  if (v.spot_until < t.now() && v.spot_look_at < t.now()) {
    v.spot_look_at = soon(t, kAgainMs, kAgainMs);
    if (t.c.spot_asked_at != t.now()) {
      t.c.spot_asked_at = t.now();
      Hiding asks{&t, t.mood().enemy, {}, {}};
      ge::gen3::BotAttack attack;
      attack.self = attack.centre = t.origin();
      if (leader >= 0) attack.centre = place_of(t, leader);
      attack.enemy = place_of(t, t.mood().enemy);
      attack.range = leader >= 0 ? kRtcwLeaderFar : kWithin;
      attack.allowed = rtcw_cast_ways();
      attack.can_attack = {&Hiding::hits, &asks};
      if (ge::gen3::bot_attack_spot(*w.lib, *w.routes, attack, w.attack, v.spot) != 0)
        v.spot_until = t.now() + kGoesMs;
    }
  }
  if (v.spot_until <= t.now()) return false;
  const bool astray = leader >= 0 && sh::length(v.spot - place_of(t, leader)) > kRtcwLeaderFar;
  if (astray || !rtcw_campaign_move_to(t, v.spot, -1)) {
    v.spot_until = 0;
    return false;
  }
  if (sh::length(v.spot - t.origin()) < kReached) {
    v.spot_until = 0;
    if (leader < 0) v.spot_look_at = t.now() + kRestMs;
  }
  return true;
}

}  // namespace shooters_edge::server
