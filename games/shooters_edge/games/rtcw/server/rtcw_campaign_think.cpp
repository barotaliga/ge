// Return to Castle Wolfenstein's character think over the game (rtcw_campaign_think.hpp).
//
// ge:summary Return to Castle Wolfenstein's character think over the game: rest, chase, stand by,
// ge:summary go to see a friend
// ge:keywords rtcw cast think idle chase chase-idle inspect-friendly campaign-frame
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

#include "core/libm/libm.hpp"
#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_company.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_cover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_danger.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_doorway.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_grenade.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_mount.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_powers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_roll.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_hear.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_idle.hpp"

namespace shooters_edge::server {

namespace {

sh::Vec3f to_vec(const float v[3]) { return {v[0], v[1], v[2]}; }

// What a character's body gives its move.
RtcwMoveBody move_body(const RtcwGame& game, const RtcwCampaign& c, const RtcwCampaignCast& cast,
                       int32_t slot) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  RtcwMoveBody b;
  b.slot = slot;
  b.origin = to_vec(ps.origin);
  b.velocity = to_vec(ps.velocity);
  b.view = to_vec(ps.view_angles);
  b.view_height = static_cast<float>(ps.view_height);
  b.think_s = static_cast<float>(game.level_time - game.previous_time) / 1000;
  b.running_speed =
      cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kRunningSpeed)];
  b.on_ground = ps.ground_entity != gc::kRtcwEntityNone;
  b.ducked = (ps.move_flags & gc::kRtcwFlagDucked) != 0;
  b.knocked = (ps.move_flags & gc::kRtcwFlagTimeKnockback) != 0 && ps.move_time > 0;
  b.fired = c.fights[static_cast<size_t>(slot)].attacks;
  b.walk_forward = (cast.setup.flags & gc::kRtcwCastWalksForward) != 0;
  b.route_by_hand = c.marks[static_cast<size_t>(slot)].routed;
  b.water_jump = (ps.move_flags & gc::kRtcwFlagTimeWaterJump) != 0 && ps.move_time > 0;
  return b;
}

// Whether a client slot holds the player or a joined character.
bool slot_in(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  if (slot == 0) return game.ents[0].s.type == gc::kRtcwTypePlayer;
  return c.cast_in[static_cast<size_t>(slot)] >= 0;
}

// The entity a character's script goes to, -1.
int32_t goto_entity_of(const RtcwCampaign& c, const RtcwCampaignCast& cast) {
  return cast.script >= 0 ? c.scripts[static_cast<size_t>(cast.script)].script.status.goto_entity
                          : -1;
}

}  // namespace

std::string_view rtcw_campaign_name_of(const RtcwCampaign& c, int32_t slot) {
  if (slot == 0) return "player";
  const int32_t at = c.cast_in[static_cast<size_t>(slot)];
  return at < 0 ? std::string_view{} : std::string_view{c.casts[static_cast<size_t>(at)].name};
}

sh::Vec3f rtcw_campaign_followed_at(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  const RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  return t.follow == kRtcwFollowsPlace ? t.place
                                       : game.ents[static_cast<size_t>(t.follow)].r.origin;
}

RtcwHandsOf rtcw_campaign_hands_of(const RtcwGame& game, const RtcwCampaign& c,
                                   const RtcwCampaignCast& cast, int32_t slot) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const RtcwCastDrive& d = c.drives[static_cast<size_t>(slot)];
  const RtcwMood& mood = c.moods[static_cast<size_t>(slot)];
  RtcwHandsOf of;
  of.now = game.level_time;
  of.view = d.view;
  of.ideal = d.ideal;
  for (int i = 0; i < 3; ++i) of.delta_angles[i] = ps.delta_angles[i];
  of.state = c.minds[static_cast<size_t>(slot)].state;
  of.can_crouch =
      cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kAttackCrouch)] != 0;
  of.on_ground = ps.ground_entity != gc::kRtcwEntityNone;
  of.lock_turned = c.acting[static_cast<size_t>(slot)].view_held_until >= game.level_time;
  of.view_held = c.thinks[static_cast<size_t>(slot)].view_locked;
  of.has_enemy = mood.enemy >= 0;
  of.pause_until = mood.pause_until;
  of.hold_move_until = c.holds[static_cast<size_t>(slot)].still_until;
  of.walk_forward = (cast.setup.flags & gc::kRtcwCastWalksForward) != 0;
  of.zooming = c.marks[static_cast<size_t>(slot)].zooming;
  of.reload = c.fights[static_cast<size_t>(slot)].reloads;
  of.trigger_free_at = c.fights[static_cast<size_t>(slot)].released_until;
  return of;
}

namespace {

// The script of the character in `slot` hearing `blocked` naming `entity`.
struct Ear {
  const RtcwCastEar* ear;
  const RtcwCampaign* c;
};

bool blocked_heard(void* ctx, int32_t slot, int32_t entity) {
  const auto& e = *static_cast<const Ear*>(ctx);
  const RtcwMoodAnswer a =
      e.ear->event(e.ear->ctx, slot, RtcwCastEvent::kBlocked, rtcw_campaign_name_of(*e.c, entity));
  return a.found || a.denied;
}

// A move of the character in `slot` over its bot map towards `goal`, then its look for what
// blocks it: false when the move failed.
bool move_over_map(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                   const RtcwMoveGoal& goal, Ear& ear) {
  RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  const RtcwMoveOut out = rtcw_cast_move_to(*w.lib, c.thinks[static_cast<size_t>(slot)], m,
                                            move_body(game, c, cast, slot), goal);
  if (out.view_set) c.drives[static_cast<size_t>(slot)].ideal = out.ideal;
  rtcw_campaign_look_blocked(game, c, cast, slot, rtcw_campaign_hands_of(game, c, cast, slot), goal,
                             out.on_obstacle, ear.ear->bodies, {&ear, blocked_heard});
  if (out.failure) return false;
  if (goal.entity <= 0 || goal.entity >= kRtcwWatchSlots || goal.area == 0) return true;
  RtcwCastMove& of = c.moves[static_cast<size_t>(goal.entity)];
  of.area = goal.area;
  of.area_at = game.level_time;
  return true;
}

// A character asked to step aside moves to where it found to go: true while it is asked.
bool move_aside(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                Ear& ear) {
  const RtcwBlock& b = c.blocks[static_cast<size_t>(slot)];
  if (b.aside_until <= game.level_time) return false;
  RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
  if (w.lib == nullptr) return true;
  RtcwMoveGoal goal;
  goal.at = b.aside_at;
  goal.area = rtcw_cast_goal_area(*w.aas, nullptr, game.level_time, goal.at);
  move_over_map(game, c, cast, slot, goal, ear);
  return true;
}

// The same, walking for this frame unless it crouches.
void step_aside(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                Ear& ear) {
  if (!move_aside(game, c, cast, slot, ear)) return;
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  if (t.stride != RtcwStride::kCrouch) t.stride = RtcwStride::kWalk;
  t.stride_frame = true;
}

// The character's way to `follow` (what its think chases): the straight run when it is taken,
// else a move over its bot map; false when that move failed.
bool way_to(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
            int32_t follow, Ear& ear) {
  RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
  if (w.lib == nullptr ||
      rtcw_campaign_run_straight(game, c, cast, slot, rtcw_campaign_hands_of(game, c, cast, slot),
                                 w.lib->hands[static_cast<size_t>(slot)]))
    return true;
  RtcwMoveGoal goal;
  goal.at = rtcw_campaign_followed_at(game, c, slot);
  goal.entity = follow;
  goal.marker = follow != kRtcwFollowsPlace &&
                game.sp[static_cast<size_t>(follow)].spawn == kRtcwSpawnAiMarker;
  const RtcwCastMove* of =
      follow > 0 && follow < kRtcwWatchSlots ? &c.moves[static_cast<size_t>(follow)] : nullptr;
  goal.area = rtcw_cast_goal_area(*w.aas, of, game.level_time, goal.at);
  return move_over_map(game, c, cast, slot, goal, ear);
}

// The character's second idle, when its marks give it one.
void stand_idle_two(RtcwGame& game, const RtcwCampaignCast& cast, int32_t slot) {
  if ((cast.setup.flags & gc::kRtcwCastIdleTwo) != 0)
    game.clients[static_cast<size_t>(slot)].entity_flags |= kRtcwFlagStandIdleTwo;
}

// The character stands by `entity` within `reach`: by a client in the ready stand, by anything
// else in its second idle when it has one.
void stand_by(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
              int32_t entity, float reach) {
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  if (entity < kRtcwGameClients)
    game.clients[static_cast<size_t>(slot)].entity_flags &= ~kRtcwFlagStandIdleTwo;
  else
    stand_idle_two(game, cast, slot);
  rtcw_cast_chase_idle_start(t, m, entity, reach);
  rtcw_cast_turned(t, m, game.level_time);
}

// The 512-unit lines a character's look round tries, from its eye.
struct YawLines {
  const RtcwGame* game;
  int32_t slot;
  sh::Vec3f eye;
};

float yaw_line(void* ctx, float yaw) {
  const auto& l = *static_cast<const YawLines*>(ctx);
  if (l.game->space == nullptr) return 1;
  const double a = static_cast<double>(yaw) * (ge::gen3::kPi / 180.0);
  const sh::Vec3f to{static_cast<float>(ge::core::libm::cos(a)) * kRtcwYawLineLength,
                     static_cast<float>(ge::core::libm::sin(a)) * kRtcwYawLineLength, 0};
  constexpr int32_t kMask = gc::kRtcwSolid | gc::kRtcwPlayerClip | gc::kRtcwWater | gc::kRtcwSlime;
  return ge::gen3::space_trace(*l.game->space, l.game->ents.data(), l.eye, {}, {}, l.eye + to,
                               l.slot, kMask)
      .fraction;
}

// One frame of the look round of the character in `slot`.
void look_round(RtcwGame& game, RtcwCampaign& c, int32_t slot, bool may_pick) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  YawLines lines{&game, slot,
                 to_vec(ps.origin) + sh::Vec3f{0, 0, static_cast<float>(ps.view_height)}};
  RtcwIdleLookNow now;
  now.now = game.level_time;
  now.think_s = static_cast<float>(game.level_time - game.previous_time) / 1000;
  now.may_pick = may_pick;
  rtcw_cast_idle_look(c.idles[static_cast<size_t>(slot)], c.drives[static_cast<size_t>(slot)].ideal,
                      now, c.rng, {&lines, yaw_line});
}

// A character not aggressive past this goes to a noise crouching.
constexpr float kCrouchingAggression = 0.8F;

float attribute_of(const RtcwCampaignCast& cast, gc::RtcwCastAttribute a) {
  return cast.setup.attributes[static_cast<size_t>(a)];
}

// A character at rest: once it has fought, one on the allies' side looks round when tactical,
// any other faces where its last enemy really is.
void rest(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot) {
  const int32_t last = c.moods[static_cast<size_t>(slot)].last_enemy;
  if (last < 0) return;
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  if (ps.team != static_cast<int32_t>(gc::RtcwCastTeam::kAllies)) {
    rtcw_cast_face_halved(c.drives[static_cast<size_t>(slot)].ideal, to_vec(ps.origin),
                          to_vec(game.clients[static_cast<size_t>(last)].origin));
    return;
  }
  look_round(game, c, slot, attribute_of(cast, gc::RtcwCastAttribute::kTactical) != 0);
}

// The enemy a look found that it takes: the nearest, or a further one its weapon can hit now.
int32_t taken_enemy(const RtcwThinker& t, const RtcwLook& look) {
  for (int32_t i = 1; i < look.count; ++i) {
    if (const int32_t e = look.who[static_cast<size_t>(i)]; rtcw_campaign_can_hit(t, e)) return e;
  }
  return look.who[0];
}

// The look of one looking into something: true when it turned to a fight or to something else.
bool looks_up(const RtcwThinker& t) {
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out != RtcwLookOut::kEnemies) return rtcw_campaign_look_into(t, look);
  t.mood().enemy = taken_enemy(t, look);
  return rtcw_campaign_battle_start(t);
}

// Its enemy sees it, or can hit it.
bool threatened(const RtcwThinker& t) {
  const RtcwThinker it = rtcw_campaign_other(t, t.mood().enemy);
  return rtcw_campaign_aware(it, t.slot, true) || rtcw_campaign_can_hit(it, t.slot);
}

// One not bold enough to chase the enemy it found hides from it when that sees or can hit it.
bool hides_at_rest(const RtcwThinker& t) {
  constexpr float kTactical = 0.4F;
  constexpr int32_t kOutMs = 2000, kOutSpreadMs = 3000;
  using A = gc::RtcwCastAttribute;
  return t.attribute(A::kTactical) > kTactical && t.attribute(A::kAggression) < 1 &&
         !rtcw_campaign_chases(t) && threatened(t) &&
         rtcw_campaign_hide(t, t.seen(t.mood().enemy).seen_pos, kOutMs, kOutSpreadMs);
}

// Beside its leader it takes up the fight, unless its enemy knows nothing of it and it came there
// just now or would not go after it.
bool fights_in_company(const RtcwThinker& t) {
  constexpr int32_t kSettlesMs = 3000;
  return (t.think().changed_at < t.now() - kSettlesMs && rtcw_campaign_chases(t)) || threatened(t);
}

// The look of one at rest: true when its think ends there.
bool rest_looks(const RtcwThinker& t) {
  constexpr float kStandsOnIt = 16;
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out != RtcwLookOut::kEnemies) return rtcw_campaign_look_into(t, look);
  int32_t& enemy = t.mood().enemy;
  enemy = -1;
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t e = look.who[static_cast<size_t>(i)];
    if (sh::length(t.seen(e).seen_pos - t.origin()) <= kStandsOnIt) continue;
    if (enemy < 0) {
      enemy = e;
    } else if (rtcw_campaign_can_hit(t, e)) {
      enemy = e;
      rtcw_campaign_battle_start(t);
      return true;
    }
  }
  if (enemy < 0) return false;
  if (rtcw_campaign_led(t)) {
    if (fights_in_company(t)) return rtcw_campaign_battle_start(t), true;
    rtcw_campaign_lets_be(t);
    return false;
  }
  if (!hides_at_rest(t)) rtcw_campaign_battle_start(t);
  return true;
}

// Its last enemy, alive and long out of sight, taken up again.
bool resumes(const RtcwThinker& t) {
  constexpr int32_t kLostMs = 5000;
  const int32_t last = t.mood().last_enemy;
  const int32_t lost = t.now() - kLostMs;
  if (rtcw_campaign_led(t) || last < 0 ||
      t.game.clients[static_cast<size_t>(last)].stats[gc::kRtcwStatHealth] <= 0 ||
      t.seen(last).direct_at >= lost || t.fight().cover_at >= lost)
    return false;
  t.mood().enemy = last;
  rtcw_campaign_battle_start(t);
  return true;
}

// The character's script waits while it looks into a friend.
void hold_script(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast) {
  if (cast.script < 0) return;
  c.scripts[static_cast<size_t>(cast.script)].script.pause_until =
      game.level_time + kRtcwInspectScriptWaitMs;
}

// A character going to see a friend: it turns to its enemy, waits for the friend, gives up, goes
// to it (facing it when it cannot get there), or comes within reach; then it looks round.
void inspect_friend(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                    Ear& ear) {
  RtcwIdle& idle = c.idles[static_cast<size_t>(slot)];
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  const int32_t f = idle.inspect;
  t.follow = f;
  t.reach = kRtcwInspectReach;
  hold_script(game, c, cast);
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& fs = game.clients[static_cast<size_t>(f)];
  RtcwInspectNow now;
  now.ready = slot_in(game, c, f);
  now.may_wait = game.level_time < kRtcwJoinWaitMs;
  now.distance = sh::length(to_vec(fs.origin) - to_vec(ps.origin));
  now.settled = rtcw_campaign_afoot(game, c, slot, 1);
  now.dead = fs.stats[gc::kRtcwStatHealth] <= 0;
  now.has_enemy = c.moods[static_cast<size_t>(slot)].enemy >= 0;
  switch (rtcw_cast_inspect_step(idle, now)) {
    case RtcwInspectStep::kFight:
      rtcw_campaign_battle_start({game, c, cast, slot, *ear.ear});
      return;
    case RtcwInspectStep::kWait:
      return stand_by(game, c, cast, slot, f, kRtcwInspectReach);
    case RtcwInspectStep::kIdle:
      return rtcw_campaign_go_idle(game, c, cast, slot, true);
    case RtcwInspectStep::kMove:
      if (!way_to(game, c, cast, slot, f, ear)) {
        const sh::Vec3f origin = to_vec(ps.origin);
        const sh::Vec3f at = game.ents[static_cast<size_t>(f)].r.origin;
        if (!idle.route_seen) {
          idle.route_seen = rtcw_campaign_first_seen(c, cast, at, origin, idle.route_at);
          if (!idle.route_seen) idle.route_at = at;
        }
        c.drives[static_cast<size_t>(slot)].ideal = ge::gen3::to_angles(idle.route_at - origin);
      }
      break;
    case RtcwInspectStep::kBody:
      if (ear.ear
              ->event(ear.ear->ctx, slot, RtcwCastEvent::kInspectBodyEnd,
                      rtcw_campaign_name_of(c, f))
              .denied)
        return rtcw_campaign_go_idle(game, c, cast, slot, true);
      break;
    case RtcwInspectStep::kFriend:
      ear.ear->sees(ear.ear->ctx, slot, f);
      break;
    case RtcwInspectStep::kStay:
      break;
  }
  if (looks_up({game, c, cast, slot, *ear.ear})) return;
  look_round(game, c, slot, true);
}

// The character's script waits until `until` (ms) while it looks into something.
void pause_script(RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t until) {
  if (cast.script >= 0) c.scripts[static_cast<size_t>(cast.script)].script.pause_until = until;
}

// Script event `kind` heard at once, its script's wait set aside for it.
RtcwMoodAnswer forced_event(RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                            RtcwCastEvent kind, const Ear& ear) {
  RtcwScript* script =
      cast.script >= 0 ? &c.scripts[static_cast<size_t>(cast.script)].script : nullptr;
  const int32_t paused = script != nullptr ? script->pause_until : 0;
  if (script != nullptr) script->pause_until = 0;
  const RtcwMoodAnswer a = ear.ear->event(ear.ear->ctx, slot, kind, rtcw_campaign_name_of(c, slot));
  if (script != nullptr) script->pause_until = paused;
  return a;
}

// A character that never had an enemy faces as it spawned.
void look_home(const RtcwGame& game, RtcwCampaign& c, int32_t slot) {
  const RtcwMood& mood = c.moods[static_cast<size_t>(slot)];
  if (mood.enemy >= 0 || mood.last_enemy >= 0) return;
  const float* a = game.ents[static_cast<size_t>(slot)].s.angles;
  c.drives[static_cast<size_t>(slot)].ideal = {a[0], a[1], a[2]};
}

// Whether two places are joined by sight (every place is, with no map).
bool joined(const RtcwGame& game, sh::Vec3f a, sh::Vec3f b) { return rtcw_sees(game.sight, a, b); }

// A character looking into a bullet: it faces the strike, then the shot's start as it goes
// alert, then waits; it ends idle.
void inspect_impact(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                    const Ear& ear) {
  RtcwHearing& h = c.hearings[static_cast<size_t>(slot)];
  RtcwCastDrive& d = c.drives[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f origin = to_vec(ps.origin);
  const int32_t now = game.level_time;
  bool facing = false;
  if (h.turning) {
    d.ideal = ge::gen3::to_angles(h.impact_end - origin);
    const float off = d.ideal.y - d.view.y;
    facing = off > -1 && off < 1;
  }
  switch (rtcw_cast_impact_step(h, facing, now)) {
    case RtcwImpactStep::kTurn:
      pause_script(c, cast, h.wait_until);
      return;
    case RtcwImpactStep::kLookBack: {
      d.ideal = ge::gen3::to_angles(h.impact_start - origin);
      if (c.minds[static_cast<size_t>(slot)].state < gc::RtcwCastState::kAlert) {
        if (!ear.ear->turn(ear.ear->ctx, slot, gc::RtcwCastState::kAlert)) {
          look_home(game, c, slot);
          pause_script(c, cast, 0);
          rtcw_campaign_go_idle(game, c, cast, slot, false);
          return;
        }
        if (c.thinks[static_cast<size_t>(slot)].func != RtcwCastFunc::kInspectImpact) return;
      }
      if (ps.legs_timer != 0) h.wait_until = now + ps.legs_timer;
      pause_script(c, cast, h.wait_until);
      break;
    }
    case RtcwImpactStep::kWatch:
      break;
    case RtcwImpactStep::kDone:
      look_home(game, c, slot);
      rtcw_campaign_go_idle(game, c, cast, slot, false);
      return;
  }
  const RtcwThinker t{game, c, cast, slot, *ear.ear};
  rtcw_campaign_idle_reload(t);
  looks_up(t);
}

// A character looking into a noise: it goes there (or looks at the first point of the route it
// sees), its script hears `inspectsoundend`, and it looks round until its wait is over.
void inspect_noise(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                   Ear& ear) {
  RtcwHearing& h = c.hearings[static_cast<size_t>(slot)];
  RtcwCastDrive& d = c.drives[static_cast<size_t>(slot)];
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f origin = to_vec(ps.origin);
  RtcwNoiseNow now;
  now.now = game.level_time;
  now.distance = sh::length(h.noise_at - origin);
  now.settled = rtcw_campaign_afoot(game, c, slot, 1);
  now.has_enemy = c.moods[static_cast<size_t>(slot)].enemy >= 0;
  switch (rtcw_cast_noise_step(h, now, d.ideal.y, c.rng)) {
    case RtcwNoiseStep::kFight:
      rtcw_campaign_battle_start({game, c, cast, slot, *ear.ear});
      return;
    case RtcwNoiseStep::kMove: {
      if (attribute_of(cast, gc::RtcwCastAttribute::kAggression) <= kCrouchingAggression) {
        t.stride = RtcwStride::kCrouch;
        t.stride_frame = true;
      }
      RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
      RtcwMoveGoal goal;
      goal.at = h.noise_at;
      if (w.lib != nullptr) {
        goal.area = rtcw_cast_goal_area(*w.aas, nullptr, game.level_time, goal.at);
        if (move_over_map(game, c, cast, slot, goal, ear)) break;
      }
      sh::Vec3f at;
      if (rtcw_campaign_first_seen(c, cast, h.noise_at, origin, at)) {
        h.looking = true;
        d.ideal = ge::gen3::to_angles(at - origin);
        return;
      }
      look_home(game, c, slot);
      rtcw_campaign_go_idle(game, c, cast, slot, false);
      return;
    }
    case RtcwNoiseStep::kArrived:
      if (forced_event(c, cast, slot, RtcwCastEvent::kInspectSoundEnd, ear).denied)
        return rtcw_campaign_go_idle(game, c, cast, slot, false);
      break;
    case RtcwNoiseStep::kLook:
      if (h.looking) return;  // it only waits
      break;
    case RtcwNoiseStep::kDone:
      look_home(game, c, slot);
      rtcw_campaign_go_idle(game, c, cast, slot, false);
      return;
  }
  const RtcwThinker me{game, c, cast, slot, *ear.ear};
  if (!looks_up(me)) rtcw_campaign_idle_reload(me);
}

// Whether a character doing `f` may start looking into a bullet, or into a noise.
bool rests(RtcwCastFunc f) {
  return f == RtcwCastFunc::kIdle || f == RtcwCastFunc::kChase || f == RtcwCastFunc::kChaseIdle;
}

// A character standing by what it chased: idle, waiting, chasing it again, or facing.
void chase_idle(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                Ear& ear) {
  const RtcwThinker me{game, c, cast, slot, *ear.ear};
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f origin = to_vec(ps.origin);
  const int32_t follow = t.follow;
  RtcwChaseNow now;
  now.now = game.level_time;
  if (follow >= 0) {
    now.ready = follow >= kRtcwGameClients || slot_in(game, c, follow);
    now.distance = sh::length(rtcw_campaign_followed_at(game, c, slot) - origin);
  }
  RtcwMood& mood = c.moods[static_cast<size_t>(slot)];
  switch (rtcw_cast_chase_idle_step(t, now)) {
    case RtcwChaseIdleStep::kIdle:
      rtcw_campaign_go_idle(game, c, cast, slot, true);
      return;
    case RtcwChaseIdleStep::kWait:
      return;
    case RtcwChaseIdleStep::kChase:
      rtcw_cast_chase_start(t, follow, t.reach, true);
      rtcw_cast_turned(t, m, game.level_time);
      return;
    case RtcwChaseIdleStep::kStay:
      break;
  }
  sh::Vec3f& ideal = c.drives[static_cast<size_t>(slot)].ideal;
  if (move_aside(game, c, cast, slot, ear)) {
    t.pace = me.attribute(gc::RtcwCastAttribute::kWalkingSpeed) /
             me.attribute(gc::RtcwCastAttribute::kRunningSpeed);
  } else if (mood.enemy >= 0) {
    rtcw_campaign_attack(me);
  } else if (mood.last_enemy >= 0) {
    const sh::Vec3f dir = me.seen(mood.last_enemy).seen_pos - origin;
    if (sh::length(dir) < 1)
      ideal.x = 0;
    else
      ideal = ge::gen3::to_angles(dir);
    rtcw_campaign_idle_reload(me);
  } else if (follow < kRtcwGameClients) {
    sh::Vec3f dir = game.ents[static_cast<size_t>(follow)].r.origin - origin;
    dir.z +=
        static_cast<float>(game.clients[static_cast<size_t>(follow)].view_height - ps.view_height);
    ideal = ge::gen3::to_angles(dir);
  }
  const RtcwLook look = ear.ear->look(ear.ear->ctx, slot);
  if (look.out == RtcwLookOut::kEnemies)
    mood.enemy = look.who[0];
  else
    rtcw_campaign_look_into(me, look);
}

// A chasing character's frame: it goes idle, stands by, or moves towards what it chases over its
// bot map.
void chase(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot, Ear& ear) {
  using A = gc::RtcwCastAttribute;
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f origin = to_vec(ps.origin);
  const int32_t follow = t.follow;
  RtcwChaseNow now;
  now.now = game.level_time;
  now.grounded = rtcw_campaign_afoot(game, c, slot, 1);
  float distance = 0;
  if (follow >= 0) {
    const bool client = follow < kRtcwGameClients;
    const sh::Vec3f dest = client ? to_vec(game.clients[static_cast<size_t>(follow)].origin)
                                  : rtcw_campaign_followed_at(game, c, slot);
    distance = sh::length(dest - origin);
    now.scripted = follow == goto_entity_of(c, cast);
    now.ready = !client || slot_in(game, c, follow);
    now.waits = client;
  }
  now.distance = distance;
  switch (rtcw_cast_chase_step(t, now)) {
    case RtcwChaseStep::kIdle:
      rtcw_campaign_go_idle(game, c, cast, slot, true);
      return;
    case RtcwChaseStep::kHold: {
      const RtcwThinker me{game, c, cast, slot, *ear.ear};
      if (follow != c.company[me.at()].leader)
        return stand_by(game, c, cast, slot, follow, t.reach);
      if (!rtcw_campaign_closes_up(me, distance))
        return rtcw_campaign_go_idle(game, c, cast, slot, true);
      break;
    }
    case RtcwChaseStep::kMove:
      break;
  }
  way_to(game, c, cast, slot, follow, ear);
  const auto attribute = [&](A a) { return cast.setup.attributes[static_cast<size_t>(a)]; };
  rtcw_cast_chase_slows(
      t, distance, false,
      {attribute(A::kRunningSpeed), attribute(A::kWalkingSpeed), attribute(A::kCrouchingSpeed)});
  step_aside(game, c, cast, slot, ear);
  const RtcwThinker me{game, c, cast, slot, *ear.ear};
  if (me.mood().enemy >= 0) return rtcw_campaign_attack(me);
  const RtcwLook look = ear.ear->look(ear.ear->ctx, slot);
  if (look.out == RtcwLookOut::kEnemies)
    me.mood().enemy = taken_enemy(me, look);
  else if (rtcw_campaign_look_into(me, look))
    return;
  rtcw_campaign_idle_reload(me);
}

// A character's frame at rest.
void idle(const RtcwThinker& t, Ear& ear) {
  if (rtcw_campaign_catches_up(t)) return;
  if (rest_looks(t)) return;
  if (t.mind().state >= gc::RtcwCastState::kCombat)
    ear.ear->turn(ear.ear->ctx, t.slot, gc::RtcwCastState::kAlert);
  if (resumes(t)) return;
  rest(t.game, t.c, t.cast, t.slot);
  step_aside(t.game, t.c, t.cast, t.slot, ear);
  rtcw_campaign_idle_reload(t);
}

}  // namespace

void rtcw_campaign_go_idle(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                           int32_t slot, bool forget_enemy) {
  rtcw_cast_idle(c.thinks[static_cast<size_t>(slot)], c.moves[static_cast<size_t>(slot)],
                 game.level_time, true);
  c.idles[static_cast<size_t>(slot)].inspect = -1;
  if (forget_enemy) c.moods[static_cast<size_t>(slot)].enemy = -1;
  stand_idle_two(game, cast, slot);
}

void rtcw_campaign_think_begins(const RtcwThinker& t) {
  rtcw_cast_think_begins(t.think());
  if (int32_t& leader = t.c.company[t.at()].leader;
      leader >= 0 && t.game.clients[static_cast<size_t>(leader)].stats[gc::kRtcwStatHealth] <= 0)
    leader = -1;
  t.ps().entity_flags &= ~(kRtcwFlagHeadLook | kRtcwFlagTurnsWhole);
  if (t.mood().enemy >= 0) t.ps().entity_flags &= ~kRtcwFlagStandIdleTwo;
  rtcw_campaign_powers_begin(t);
  rtcw_campaign_fight_begins(t);
}

void rtcw_campaign_think(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                         int32_t slot, const RtcwCastEar& ear) {
  Ear e{&ear, &c};
  const RtcwThinker t{game, c, cast, slot, ear};
  const RtcwCastFunc func = t.think().func;
  if (func == RtcwCastFunc::kMountedGun)
    return rtcw_campaign_mounted(t);  // it stays, come what may
  if (rtcw_campaign_guest_ducks(t)) return;
  const bool runs = t.c.guests[t.at()].guest == 0 && rtcw_campaign_turns_from_danger(t);
  if (runs || rtcw_campaign_turns_to_doorway(t)) return;
  switch (func) {
    case RtcwCastFunc::kIdle:
      idle(t, e);
      break;
    case RtcwCastFunc::kChase:
      chase(game, c, cast, slot, e);
      break;
    case RtcwCastFunc::kChaseIdle:
      chase_idle(game, c, cast, slot, e);
      break;
    case RtcwCastFunc::kInspectFriend:
      inspect_friend(game, c, cast, slot, e);
      break;
    case RtcwCastFunc::kInspectImpact:
      return inspect_impact(game, c, cast, slot, e);
    case RtcwCastFunc::kInspectNoise:
      inspect_noise(game, c, cast, slot, e);
      break;
    case RtcwCastFunc::kBattle:
      return rtcw_campaign_battle(t);
    case RtcwCastFunc::kBattleChase:
      return rtcw_campaign_battle_chase(t);
    case RtcwCastFunc::kTakeCover:
      return rtcw_campaign_take_cover(t);
    case RtcwCastFunc::kHunt:
      return rtcw_campaign_hunt(t);
    case RtcwCastFunc::kAmbush:
      return rtcw_campaign_ambush(t);
    case RtcwCastFunc::kAvoidDanger:
      return rtcw_campaign_avoid_danger(t);
    case RtcwCastFunc::kFlush:
      return rtcw_campaign_flush(t);
    case RtcwCastFunc::kKick:
      return rtcw_campaign_kick(t);
    case RtcwCastFunc::kRoll:
      return rtcw_campaign_roll(t);
    case RtcwCastFunc::kDoorway:
      return rtcw_campaign_doorway(t);
    case RtcwCastFunc::kMountedGun:
      return rtcw_campaign_mounted(t);
    case RtcwCastFunc::kOwnMove:
      return rtcw_campaign_own_move(t);
    case RtcwCastFunc::kFlip:
      return rtcw_campaign_flip(t);
  }
  if (t.think().func == func &&
      rtcw_cast_head_looks(t.mood().enemy >= 0, t.attribute(gc::RtcwCastAttribute::kTactical),
                           c.idles[t.at()].no_head_look))
    t.ps().entity_flags |= kRtcwFlagHeadLook;
}

bool rtcw_campaign_move_over_map(const RtcwThinker& t, const RtcwMoveGoal& goal) {
  Ear e{&t.ear, &t.c};
  return move_over_map(t.game, t.c, t.cast, t.slot, goal, e);
}

bool rtcw_campaign_move_aside(const RtcwThinker& t) {
  Ear e{&t.ear, &t.c};
  return move_aside(t.game, t.c, t.cast, t.slot, e);
}

bool rtcw_campaign_look_into(const RtcwThinker& t, const RtcwLook& look) {
  const bool calm = t.mind().state < gc::RtcwCastState::kCombat;
  switch (look.out) {
    case RtcwLookOut::kNothing:
    case RtcwLookOut::kEnemies:
      return false;
    case RtcwLookOut::kQuery:
      return true;
    case RtcwLookOut::kInspect:
      return rtcw_campaign_inspect_asked(t.game, t.c, t.cast, t.slot, look.who[0], t.ear);
    case RtcwLookOut::kHeard:
      if (calm) rtcw_campaign_noise_heard(t.game, t.c, t.cast, t.slot, t.ear);
      return calm;
    case RtcwLookOut::kImpact:
      if (calm) rtcw_campaign_impact_heard(t.game, t.c, t.cast, t.slot, t.ear);
      return calm;
  }
  return false;
}

bool rtcw_campaign_inspect_asked(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                 int32_t slot, int32_t friend_slot, const RtcwCastEar& ear) {
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  RtcwIdle& idle = c.idles[static_cast<size_t>(slot)];
  const auto health = [&](int32_t s) {
    return game.clients[static_cast<size_t>(s)].stats[gc::kRtcwStatHealth];
  };
  if (t.func == RtcwCastFunc::kInspectFriend &&
      !(health(idle.inspect) <= 0 && health(friend_slot) > 0))
    return false;
  RtcwInspectAsk ask;
  ask.dead = health(friend_slot) <= 0;
  ask.fighting = c.minds[static_cast<size_t>(friend_slot)].state >= gc::RtcwCastState::kCombat;
  hold_script(game, c, cast);
  if (!ask.dead)
    ask.denied = ear.event(ear.ctx, slot, RtcwCastEvent::kInspectFriendlyCombatStart,
                           rtcw_campaign_name_of(c, friend_slot))
                     .denied;
  RtcwSeen& seen = c.minds[static_cast<size_t>(slot)].seen[static_cast<size_t>(friend_slot)];
  if (!rtcw_cast_inspect_start(idle, friend_slot, seen, ask)) return false;
  // a timid one hides from a fight rather than go to it
  constexpr float kTimid = 0.3F;
  constexpr int32_t kHidesMs = 10000;
  const RtcwThinker me{game, c, cast, slot, ear};
  if (!ask.dead && ask.fighting && me.attribute(gc::RtcwCastAttribute::kAggression) < kTimid &&
      rtcw_campaign_find_cover(me, friend_slot,
                               to_vec(game.clients[static_cast<size_t>(friend_slot)].origin))) {
    me.fight().cover_at = game.level_time + kHidesMs;
    pause_script(c, cast, me.fight().cover_at);
    rtcw_campaign_take_cover_start(me);
    return true;
  }
  rtcw_cast_chase_start(t, friend_slot, kRtcwInspectReach, false);
  t.func = RtcwCastFunc::kInspectFriend;
  rtcw_cast_turned(t, c.moves[static_cast<size_t>(slot)], game.level_time);
  return true;
}

void rtcw_campaign_impact_heard(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                int32_t slot, const RtcwCastEar& ear) {
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  if (!rests(t.func)) return;
  RtcwHearing& h = c.hearings[static_cast<size_t>(slot)];
  rtcw_cast_impact_start(h, game.level_time);
  pause_script(c, cast, h.wait_until);
  if (!ear.event(ear.ctx, slot, RtcwCastEvent::kBulletImpactSound, "").found)
    rtcw_anims_event(game.anims, game.clients[static_cast<size_t>(slot)],
                     gc::kRtcwEventBulletImpact, false, true);
  const sh::Vec3f origin = to_vec(game.clients[static_cast<size_t>(slot)].origin);
  if (!joined(game, h.impact_start, origin) && h.impact_from >= 0) {
    sh::Vec3f at;
    if (rtcw_campaign_first_seen(c, cast, game.ents[static_cast<size_t>(h.impact_from)].r.origin,
                                 origin, at))
      h.impact_start = at;
  }
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  rtcw_cast_idle(t, m, game.level_time, false);
  t.func = RtcwCastFunc::kInspectImpact;
  rtcw_cast_turned(t, m, game.level_time);
}

void rtcw_campaign_noise_heard(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                               int32_t slot, const RtcwCastEar& ear) {
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  if (!rests(t.func) && t.func != RtcwCastFunc::kInspectNoise) return;
  c.moods[static_cast<size_t>(slot)].heard_at = 0;
  const Ear e{&ear, &c};
  const RtcwMoodAnswer a = forced_event(c, cast, slot, RtcwCastEvent::kInspectSoundStart, e);
  if (a.denied) return;
  if (c.minds[static_cast<size_t>(slot)].state < gc::RtcwCastState::kAlert)
    ear.turn(ear.ctx, slot, gc::RtcwCastState::kAlert);
  if (!a.found)
    rtcw_anims_event(game.anims, game.clients[static_cast<size_t>(slot)],
                     gc::kRtcwEventInspectSound, false, true);
  RtcwHearing& h = c.hearings[static_cast<size_t>(slot)];
  h.wait_until = game.level_time + kRtcwInspectScriptWaitMs;
  pause_script(c, cast, h.wait_until);
  h.looking = false;
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  rtcw_cast_idle(t, m, game.level_time, false);
  t.func = RtcwCastFunc::kInspectNoise;
  rtcw_cast_turned(t, m, game.level_time);
}

}  // namespace shooters_edge::server
