// Return to Castle Wolfenstein's mounted guns in a match (rtcw_match_mounted.hpp).
//
// ge:summary Return to Castle Wolfenstein's match guns taken, followed, fired, broken and mended
// ge:keywords rtcw match mounted-gun misc_mg42 dismount tracer-seed repair engineer-charge
// ge:skill shooter
// ge:test tests/rtcw_match_mounted_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"

#include <algorithm>
#include <cmath>

#include "gen3/angles.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kThinkMs = 50;
constexpr float kThinksASecond = 1000.0f / kThinkMs;

sh::Vec3f vec(const float v[3]) { return {v[0], v[1], v[2]}; }
void put(float to[3], sh::Vec3f v) { to[0] = v.x, to[1] = v.y, to[2] = v.z; }
sh::Vec3f whole(sh::Vec3f v) { return {std::trunc(v.x), std::trunc(v.y), std::trunc(v.z)}; }
float turn_of(float a) { return std::remainder(a, g3::kTurn); }

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }
gc::RtcwPlayerState& state_of(RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)];
}

sh::Vec3f behind(const RtcwEnt& gun, sh::Vec3f points, float height) {
  constexpr float kBack = 36;
  const sh::Vec3f at = gun.r.origin - sh::angle_vectors(points).forward * kBack;
  return {at.x, at.y, height};
}

// The gun turning so that it points `to` when it thinks next.
void turn_to(RtcwEnt& gun, sh::Vec3f to, int32_t now) {
  const sh::Vec3f from = vec(gun.s.apos.base);
  const sh::Vec3f by{turn_of(to.x - from.x), turn_of(to.y - from.y), turn_of(to.z - from.z)};
  put(gun.s.apos.delta, whole(by * kThinksASecond));
  gun.s.apos.time = now;
  gun.s.apos.duration = kThinkMs;
}

void stand_behind(RtcwGameRules& r, const RtcwGunPost& g) {
  RtcwEnt& gun = ent_of(r, g.entity);
  RtcwEnt& body = ent_of(r, g.user);
  gc::RtcwPlayerState& ps = state_of(r, g.user);
  const sh::Vec3f at = whole(behind(gun, vec(gun.s.apos.base), body.r.origin.z));
  put(ps.origin, at);
  ps.velocity[0] = ps.velocity[1] = 0;
  body.r.origin = at;
  put(body.s.origin, at);
  put(body.s.pos.base, at);
  body.s.pos.delta[0] = body.s.pos.delta[1] = 0;
  g3::space_link(r.space, body);
}

// Whoever lets go inside something is where they took the gun again.
void unstick(RtcwGameRules& r, const RtcwGunPost& g) {
  RtcwEnt& body = ent_of(r, g.user);
  const RtcwTrace here =
      g3::space_trace(r.space, r.game.ents.data(), body.r.origin, body.r.mins, body.r.maxs,
                      body.r.origin, g.user, gc::kRtcwMaskPlayerSolid);
  if (!here.start_solid) return;
  put(state_of(r, g.user).origin, g.taken_from);
  body.r.origin = g.taken_from;
  put(body.s.origin, g.taken_from);
  put(body.s.pos.base, whole(g.taken_from));
  g3::space_link(r.space, body);
}

bool still_held(const RtcwGameRules& r, const RtcwGunPost& g) {
  constexpr float kFar = 96;
  if (g.user < 0 || size_t(g.user) >= r.seats.size()) return false;
  if (r.seats[size_t(g.user)].state != RtcwSeatState::kPlaying) return false;
  if (r.match.players[size_t(g.user)].watching != RtcwWatching::kNone) return false;
  if (r.game.clients[size_t(g.user)].stats[gc::kRtcwStatHealth] <= 0) return false;
  const sh::Vec3f off =
      r.game.ents[size_t(g.entity)].r.origin - r.game.ents[size_t(g.user)].r.origin;
  return sh::length(off) < kFar;
}

// The next number of the row every client counts along too, as -1 to 1.
float stray_of(int32_t& seed) {
  constexpr uint32_t kTimes = 69069, kSteps = 65536;
  seed = int32_t(uint32_t(seed) * kTimes + 1);
  return float(uint32_t(seed) % kSteps) * (2.0f / float(kSteps)) - 1;
}

}  // namespace

bool rtcw_match_gun_take(RtcwGameRules& r, int32_t entity, int32_t slot) {
  constexpr float kHighest = 40;
  RtcwGunPost* g = rtcw_gun_at(r.game.guns, entity);
  if (!g || g->user >= 0 || g->wrecked) return false;
  RtcwEnt& gun = ent_of(r, entity);
  RtcwEnt& body = ent_of(r, slot);
  gc::RtcwPlayerState& ps = state_of(r, slot);
  const float over = gun.r.origin.z - body.r.origin.z;
  const bool ahead = sh::dot(body.r.origin - gun.r.origin, sh::angle_vectors(g->rest).forward) > 0;
  if (over <= 0 || over >= kHighest || ahead || ps.grenade_time_left != 0 ||
      (ps.move_flags & gc::kRtcwFlagDucked) != 0 || ps.weapon == gc::kRtcwMpWeaponSniperrifle)
    return false;
  g->user = slot;
  g->hold = RtcwGunHold::kManned;
  g->taken_from = behind(gun, vec(gun.s.apos.base), body.r.origin.z);
  gun.r.owner = gun.s.other_entity = slot;
  put(ps.velocity, {});
  put(body.s.pos.delta, {});
  rtcw_use_named(r, r.game.sp[size_t(entity)].target, entity, slot);
  return true;
}

void rtcw_match_gun_free(RtcwGameRules& r, RtcwGunPost& g) {
  if (g.user >= 0) {
    gc::RtcwPlayerState& ps = state_of(r, g.user);
    ps.persistant[kRtcwMpKeptMountedGun] = 0;
    ps.entity_flags &= ~gc::kRtcwFlagMountedGun;
    ps.view_locked = ps.view_locked_entity = 0;
    ps.gun_fx = 0;
  }
  RtcwEnt& gun = ent_of(r, g.entity);
  gun.r.owner = gc::kRtcwEntityNone;
  gun.s.other_entity = g.entity;
  g.user = -1;
  g.hold = RtcwGunHold::kNone;
}

bool rtcw_match_gun_leave(RtcwGameRules& r, int32_t slot) {
  RtcwGunPost* g = rtcw_gun_of(r.game.guns, slot);
  if (!g) return false;
  unstick(r, *g);
  rtcw_match_gun_free(r, *g);
  return true;
}

gc::RtcwMountedGun rtcw_match_gun_hold(const RtcwGameRules& r, int32_t slot) {
  const RtcwGunPost* g = rtcw_gun_of(r.game.guns, slot);
  if (!g) return {};
  return {.vertical_arc = g->arc_v,
          .horizontal_arc = g->arc_h,
          .center = {turn_of(g->rest.x), turn_of(g->rest.y), turn_of(g->rest.z)}};
}

void rtcw_match_gun_touch(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kLocked = 3;
  RtcwGunPost* g = rtcw_gun_of(r.game.guns, slot);
  gc::RtcwPlayerState& ps = state_of(r, slot);
  if (!g || ps.stats[gc::kRtcwStatHealth] <= 0) return;
  const RtcwEnt& body = ent_of(r, slot);
  if (!g3::space_contact_capsule(r.space, body.r.origin + body.r.mins, body.r.origin + body.r.maxs,
                                 ent_of(r, g->entity)))
    return;
  ps.view_locked = kLocked;
  ps.view_locked_entity = g->entity;
  ps.gun_fx = 0;
  stand_behind(r, *g);
}

void rtcw_match_gun_fire(RtcwGameRules& r, int32_t slot) {
  constexpr float kOver = 16, kStray = 100;
  constexpr int32_t kRound = 20, kNoMarks = 0x10, kFleshHit = 141, kWallHit = 142;
  const RtcwGunPost* g = rtcw_gun_of(r.game.guns, slot);
  if (!g) return;
  const int32_t gun = g->entity;
  const sh::ViewAxes way = sh::angle_vectors(vec(state_of(r, slot).view_angles));
  const sh::Vec3f muzzle = whole(vec(ent_of(r, gun).s.pos.base) + way.up * kOver);
  int32_t seed = ge::core::int_in(r.dice, 0, 255);
  const float across = stray_of(seed) * kStray;
  const float up = stray_of(seed) * kStray;
  const sh::Vec3f end =
      muzzle + way.forward * gc::kRtcwShotReach + way.right * across + way.up * up;
  const RtcwTrace met = g3::space_trace(r.space, r.game.ents.data(), muzzle, {}, {}, end, gun,
                                        gc::rtcw_mask_shot(false));
  const bool sky = (met.surface_flags & kNoMarks) != 0;
  const bool body = !sky && rtcw_is_body(r, met.entity);
  const sh::Vec3f at = sky ? met.end : gc::rtcw_shot_mark(met.end, muzzle);
  RtcwEnt& told = rtcw_tell(r, at, kRtcwSpEventWallHit);
  told.s.type = kRtcwTypeEvents + (body ? kFleshHit : kWallHit);
  told.s.other_entity = gun;
  told.s.other_entity2 = slot;
  told.s.effect_times[0] = seed;
  if (sky) return;
  if (body) {
    told.s.event_parm = met.entity;
    rtcw_match_harm(r, {.target = met.entity,
                        .attacker = slot,
                        .way = way.forward,
                        .at = at,
                        .damage = kRound,
                        .cause = gc::kRtcwDeathMachinegun});
    return;
  }
  sh::Vec3f thrown = way.forward - met.normal * (2 * sh::dot(way.forward, met.normal));
  sh::normalize(thrown);
  const float d[3] = {thrown.x, thrown.y, thrown.z};
  told.s.event_parm = gc::protocol::direction_index(d);
  rtcw_break_harm(r, met.entity, slot, kRound, gc::kRtcwDeathMachinegun);
}

void rtcw_match_guns_frame(RtcwGameRules& r) {
  constexpr int32_t kSwingsMs = 1000;  // how long after its last user it still turns to its rest
  if (r.match.round.shown_ms != 0) return;
  const int32_t now = r.game.level_time;
  for (RtcwGunPost& g : r.game.guns) {
    if (now < g.next_think) continue;
    g.next_think = now + kThinkMs;
    RtcwEnt& gun = ent_of(r, g.entity);
    if (g.swings_until > now) {
      float at[3];
      rtcw_path_at(gun.s.apos, now, at);
      put(gun.s.apos.base, vec(at));
    }
    if (still_held(r, g)) {
      gc::RtcwPlayerState& ps = state_of(r, g.user);
      ps.move_flags &= ~gc::kRtcwFlagDucked;
      ps.persistant[kRtcwMpKeptMountedGun] = 1;
      turn_to(gun, vec(ps.view_angles), now);
      g.swings_until = now + kSwingsMs;
      stand_behind(r, g);
    } else {
      if (g.user >= 0) rtcw_match_gun_free(r, g);
      if (g.swings_until > now) turn_to(gun, g.rest, now);
    }
    gun.r.angles = vec(gun.s.apos.base);
  }
}

void rtcw_match_gun_break(RtcwGameRules& r, RtcwGunPost& g) {
  constexpr int32_t kWreck = 2;
  RtcwEnt& gun = ent_of(r, g.entity);
  gun.s.frame = kWreck;
  gun.s.flags = gc::kRtcwMpFlagSmokes;
  g.wrecked = true;
  g.health = g.base_health = 0;
  if (g.user < 0) return;
  unstick(r, g);
  rtcw_match_gun_free(r, g);
}

bool rtcw_match_gun_mend(RtcwGameRules& r, int32_t entity, int32_t slot) {
  constexpr int32_t kCosts = 150, kStroke = 3, kWhole = 255, kWorth = 2, kMended = 37;
  RtcwGunPost* g = rtcw_gun_at(r.game.guns, entity);
  if (!g || !g->wrecked) return false;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  const int32_t now = r.game.level_time;
  ps.class_weapon_time = std::max(ps.class_weapon_time, now - r.set.engineer_charge_ms) + kCosts;
  if (ps.class_weapon_time > now) {
    ps.class_weapon_time = now;  // nothing left of the charge
    return true;
  }
  if (g->health < kWhole) {
    g->health += kStroke;
    return true;
  }
  g->wrecked = false;
  g->health = g->base >= 0 ? 1 : kRtcwMatchGunHealth;
  g->base_health = kRtcwMatchGunHealth;
  RtcwEnt& gun = ent_of(r, entity);
  gun.s.frame = 0;
  gun.s.flags &= ~gc::kRtcwMpFlagSmokes;
  rtcw_match_score(r, slot, kWorth);
  r.out.push_back({slot, "cp \"You have repaired the MG42!\n\""});
  gc::rtcw_add_event(ps, kMended, 0);
  return true;
}

}  // namespace shooters_edge::server
