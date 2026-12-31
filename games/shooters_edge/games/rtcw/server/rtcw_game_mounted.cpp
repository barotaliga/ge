// Return to Castle Wolfenstein's mounted guns in the campaign (rtcw_game_mounted.hpp).
//
// ge:summary Return to Castle Wolfenstein's mounted guns: spawn, taking, turning, rounds, wrecks
// ge:keywords rtcw mounted-gun misc_mg42 mount fire-arc view-lock muzzle-flash
// ge:skill shooter
// ge:test tests/rtcw_game_mounted_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_mounted.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "core/libm/libm.hpp"
#include "gen3/angles.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kThinkMs = 50;
constexpr float kThinksASecond = 1000.0f / kThinkMs;
constexpr float kLift = 24;      // the gun over the map's place, and its base under it
constexpr float kBehind = 36;    // its user's place
constexpr float kReleases = 10;  // degrees off rest at which it lets go

float apart(float a, float b) {
  float d = std::fmod(a - b, g3::kTurn);
  if (d > g3::kTurn / 2) d -= g3::kTurn;
  if (d < -g3::kTurn / 2) d += g3::kTurn;
  return d;
}
sh::Vec3f apart(sh::Vec3f a, sh::Vec3f b) {
  return {apart(a.x, b.x), apart(a.y, b.y), apart(a.z, b.z)};
}

// `a` as a command can say it.
float on_grid(float a) { return g3::kTurn / 65536.0f * float(gc::rtcw_angle_to_short(a)); }

sh::Vec3f vec(const float v[3]) { return {v[0], v[1], v[2]}; }
void put(float to[3], sh::Vec3f v) { to[0] = v.x, to[1] = v.y, to[2] = v.z; }

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }
gc::RtcwPlayerState& state_of(RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)];
}
bool is_cast(const RtcwGameRules& r, int32_t slot) {
  return (r.game.ents[size_t(slot)].r.sv_flags & kRtcwSvCast) != 0;
}

float number_of(const RtcwSpEntity& e, std::string_view key, float otherwise) {
  const std::string_view text = rtcw_sp_spawn_value(e.pairs, key);
  const float n = text.empty() ? 0 : std::strtof(std::string(text).c_str(), nullptr);
  return n == 0 ? otherwise : n;
}

void stand(RtcwEnt& e, sh::Vec3f at, sh::Vec3f angles) {
  e.r.origin = at;
  e.r.angles = angles;
  put(e.s.origin, at);
  put(e.s.pos.base, at);
  put(e.s.angles, angles);
  put(e.s.apos.base, angles);
}

sh::Vec3f points_at(const RtcwEnt& gun, int32_t ms) {
  float at[3];
  rtcw_path_at(gun.s.apos, ms, at);
  return vec(at);
}

// On its way to `to`, `share` of it each think.
void turn_to(RtcwEnt& gun, sh::Vec3f to, float share, int32_t now) {
  put(gun.s.apos.delta, apart(to, vec(gun.s.apos.base)) * (share * kThinksASecond));
  gun.s.apos.time = now;
  gun.s.apos.duration = kThinkMs;
}

void let_go(RtcwGameRules& r, RtcwGunPost& g) {
  if (g.user >= 0) {
    gc::RtcwPlayerState& ps = state_of(r, g.user);
    ps.persistant[kRtcwKeptMountedGun] = 0;
    ps.entity_flags &= ~gc::kRtcwFlagMountedGun;
    ps.view_locked = ps.view_locked_entity = 0;
    ps.gun_fx = 0;
  }
  ent_of(r, g.entity).r.owner = gc::kRtcwEntityNone;
  g.user = -1;
  g.hold = RtcwGunHold::kNone;
  g.strained_at = 0;
}

// The user behind the gun, at its own height.
void stand_behind(RtcwGameRules& r, const RtcwGunPost& g) {
  const RtcwEnt& gun = ent_of(r, g.entity);
  RtcwEnt& body = ent_of(r, g.user);
  const sh::Vec3f ahead = sh::angle_vectors(vec(gun.s.apos.base)).forward;
  sh::Vec3f at = gun.r.origin - ahead * kBehind;
  at.z = body.r.origin.z;
  put(state_of(r, g.user).origin, at);
  put(body.s.origin, at);
  put(body.s.pos.base, {std::trunc(at.x), std::trunc(at.y), std::trunc(at.z)});
  body.r.origin = at;
  g3::space_link(r.space, body);
}

// Whether `body` stands where the gun cannot be taken from.
bool in_front(const RtcwGunPost& g, const RtcwEnt& gun, const RtcwEnt& body, bool cast) {
  sh::Vec3f to = body.r.origin - gun.r.origin;
  if (g.grab_arc != 0) to.z = 0;
  sh::normalize(to);
  const float ahead = sh::dot(to, sh::angle_vectors(g.rest).forward);
  if (cast || g.grab_arc == 0) return ahead > 0;
  const auto off = float(ge::core::libm::acos(double(std::clamp(-ahead, -1.0f, 1.0f))));
  return off * (g3::kTurn / 2) / g3::kPi >= 2 * g.grab_arc;
}

// `want` brought within the gun's arcs and what it can turn in a think: whether it had to be.
bool hold_within(sh::Vec3f& want, const RtcwGunPost& g, sh::Vec3f now, bool cast) {
  constexpr float kCastDown = 10, kCastDownHigh = 20, kTurn = 30;
  const sh::Vec3f asked = want;
  const float down = !cast ? g.arc_v / 2 : g.high ? kCastDownHigh : kCastDown;
  want.x = std::clamp(want.x, -g.arc_v, down);
  if (const float off = apart(want.y, g.rest.y); std::abs(off) > g.arc_h)
    want.y = on_grid(g.rest.y + std::copysign(g.arc_h, off));
  for (int i = 0; i < 3; ++i)
    if (const float off = apart(want[i], now[i]); std::abs(off) > kTurn)
      want[i] = on_grid(now[i] + std::copysign(kTurn, off));
  return want.x != asked.x || want.y != asked.y || want.z != asked.z;
}

// A character that pulls at the end of the arc: it is turned to the arc's other end, as a hand
// slipping round the grip, and after a while of that falls off.
bool strains(sh::Vec3f& want, RtcwGunPost& g, int32_t now) {
  constexpr int32_t kFallsMs = 750;
  const float off = apart(g.rest.y, want.y);
  if (std::abs(off) <= g.arc_h) {
    g.strained_at = 0;
    return false;
  }
  want.y = on_grid(g.rest.y + std::copysign(g.arc_h, off));
  if (g.strained_at == 0)
    g.strained_at = now;
  else if (g.strained_at < now - kFallsMs)
    g.hold = RtcwGunHold::kDropped;
  return true;
}

void flame(RtcwGameRules& r, RtcwGunPost& g, sh::Vec3f at) {
  if (g.flash >= 0) rtcw_give_back(r, g.flash);
  RtcwEnt& e = rtcw_borrow(r);
  g.flash = e.s.number;
  g.flash_until = r.game.level_time + kThinkMs;
  e.s.type = 0;
  e.s.model = rtcw_file_number(r, kRtcwSpTextModels, "models/weapons2/machinegun/mg42_flash.md3");
  e.r.contents = gc::kRtcwTrigger;
  e.r.sv_flags = kRtcwSvUseCurrentOrigin;
  stand(e, at, vec(ent_of(r, g.entity).s.apos.base));
  g3::space_link(r.space, e);
}

void mark(RtcwGameRules& r, const RtcwGunPost& g, const RtcwTrace& met, sh::Vec3f at,
          sh::Vec3f way) {
  const bool body = rtcw_is_body(r, met.entity);
  RtcwEnt& told = rtcw_tell(r, at, body ? kRtcwSpEventFleshHit : kRtcwSpEventWallHit);
  told.s.other_entity = g.entity;
  if (body) {
    told.s.event_parm = met.entity;
    return;
  }
  sh::Vec3f back = way - met.normal * (2 * sh::dot(way, met.normal));
  sh::normalize(back);
  const float d[3] = {back.x, back.y, back.z};
  told.s.event_parm = gc::protocol::direction_index(d);
  told.s.other_entity2 = g.user;
}

void fire(RtcwGameRules& r, RtcwGunPost& g) {
  constexpr float kMuzzle = 40, kStray = 200;
  constexpr int32_t kPlayerRound = 18, kCastRound = 9, kNoMarks = 0x10;
  const sh::ViewAxes way = sh::angle_vectors(vec(ent_of(r, g.entity).s.apos.base));
  const sh::Vec3f muzzle = ent_of(r, g.entity).r.origin + way.forward * kMuzzle;
  const bool cast = is_cast(r, g.user);
  const float stray = cast ? kStray / g.accuracy : kStray;
  const int32_t damage = !cast ? kPlayerRound : g.damage != 0 ? g.damage : kCastRound;
  const float across = float(ge::core::range(r.dice, -1, 1)) * stray;
  const float up = float(ge::core::range(r.dice, -1, 1)) * stray;
  const sh::Vec3f end =
      muzzle + way.forward * gc::kRtcwShotReach + way.right * across + way.up * up;
  flame(r, g, muzzle);
  rtcw_tell_on(r, ent_of(r, g.entity), kRtcwSpEventFireMountedGun, 0);
  rtcw_anims_event(r.game.anims, state_of(r, g.user), gc::kRtcwEventFireWeapon, false, true);
  state_of(r, g.user).view_locked = 2;  // the view shakes

  const RtcwTrace met = g3::space_trace(r.space, r.game.ents.data(), muzzle, {}, {}, end, g.entity,
                                        gc::rtcw_mask_shot(true));
  rtcw_campaign_bullet(r.game, r.campaign, {.from = g.user, .start = muzzle, .end = met.end});
  if ((met.surface_flags & kNoMarks) != 0) return;
  const sh::Vec3f at = gc::rtcw_shot_mark(met.end, muzzle);
  mark(r, g, met, at, way.forward);
  if (rtcw_is_body(r, met.entity)) {
    // The gun does it, not who holds it: nobody's side is spared.
    rtcw_harm(r, {.target = met.entity,
                  .attacker = g.entity,
                  .way = way.forward,
                  .at = at,
                  .damage = damage,
                  .cause = gc::kRtcwDeathMachinegun});
    return;
  }
  if (rtcw_missile_shot(r, met.entity, damage)) return;
  rtcw_break_harm(r, met.entity, g.entity, damage, gc::kRtcwDeathMachinegun);
}

int32_t buttons_of(const RtcwGameRules& r, int32_t slot) {
  return is_cast(r, slot)                ? r.cast_last[size_t(slot)].buttons
         : size_t(slot) < r.seats.size() ? r.seats[size_t(slot)].last.buttons
                                         : 0;
}

bool still_held(const RtcwGameRules& r, const RtcwGunPost& g) {
  constexpr float kCastReach = 46;
  if (g.hold != RtcwGunHold::kManned ||
      r.game.clients[size_t(g.user)].stats[gc::kRtcwStatHealth] <= 0)
    return false;
  const sh::Vec3f off =
      r.game.ents[size_t(g.entity)].r.origin - r.game.ents[size_t(g.user)].r.origin;
  return !is_cast(r, g.user) || sh::length(off) < kCastReach;
}

void follow_user(RtcwGameRules& r, RtcwGunPost& g) {
  constexpr int32_t kEvery = 2;  // thinks a round
  const int32_t now = r.game.level_time;
  state_of(r, g.user).persistant[kRtcwKeptMountedGun] = 1;
  if ((buttons_of(r, g.user) & gc::kRtcwButtonAttack) == 0) {
    state_of(r, g.user).view_locked = 1;
  } else if (now / kThinkMs % kEvery == 0) {
    fire(r, g);
    if (g.user < 0) return;  // what it hit took the gun from it
  }
  turn_to(ent_of(r, g.entity), g.wanted, 1, now);
  if (!is_cast(r, g.user)) stand_behind(r, g);
}

// Back to its rest, letting its user go near it.
void swing_back(RtcwGameRules& r, RtcwGunPost& g) {
  constexpr float kShare = 0.4f, kThere = 0.01f;
  RtcwEnt& gun = ent_of(r, g.entity);
  const int32_t now = r.game.level_time;
  const sh::Vec3f off = apart(g.rest, vec(gun.s.apos.base));
  if (sh::length(off) < kThere) {
    put(gun.s.apos.base, g.rest);
    put(gun.s.apos.delta, {});
  } else {
    turn_to(gun, g.rest, kShare, now);
  }
  if (g.hold == RtcwGunHold::kNone) return;
  if (std::abs(off.y) > kReleases) {
    put(state_of(r, g.user).view_angles, points_at(gun, now + kThinkMs));
    return;
  }
  let_go(r, g);
}

void wreck(RtcwGameRules& r, RtcwGunPost& g, int32_t part) {
  constexpr int32_t kWreck = 2;
  rtcw_tell(r, ent_of(r, part).r.origin, kRtcwSpEventSound).s.event_parm =
      rtcw_file_number(r, kRtcwSpTextSounds, "sound/weapons/mg42/mg42_death.wav");
  ent_of(r, g.entity).s.frame = kWreck;
  g.wrecked = true;
  let_go(r, g);
}

}  // namespace

bool rtcw_mounted_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr float kArcLeast = 45;
  constexpr int32_t kHigh = 1;
  const bool single = r.game.single();
  const float arc = single ? 115.0f : 57.5f, arc_up = single ? 90.0f : 45.0f;
  if (e.spawn != kRtcwSpawnMiscMg42) return false;
  RtcwGunPost g;
  g.entity = e.number;
  g.rest = vec(e.angles);
  g.wanted = g.rest;
  g.arc_h = e.arc_h == 0 ? arc : std::max(e.arc_h, kArcLeast);
  g.arc_v = e.arc_v == 0 ? arc_up : e.arc_v;
  g.grab_arc = number_of(e, "grabarc", 0);
  g.accuracy = number_of(e, "accuracy", 1);
  g.damage = e.damage;
  g.health = g.base_health = e.health != 0 ? e.health : single ? 100 : kRtcwMatchGunHealth;
  g.high = (e.spawnflags & kHigh) != 0;

  RtcwEnt& gun = ent_of(r, e.number);
  gun.s.type = single ? kRtcwTypeMountedGun : kRtcwMpTypeMountedGun;
  gun.s.model = rtcw_file_number(
      r, kRtcwSpTextModels,
      single ? "models/mapobjects/weapons/mg42a.md3" : "models/multiplayer/mg42/mg42.md3");
  if (!single) {  // a match's clients keep the view within its arcs themselves
    gun.s.other_entity = e.number;
    gun.s.origin2[0] = g.arc_h;
    gun.s.origin2[1] = g.arc_v;
    put(gun.s.angles2, g.rest);
  }
  stand(gun, vec(e.origin) + sh::Vec3f{0, 0, kLift}, g.rest);
  gun.s.apos.kind = gc::kRtcwTrLinearStop;
  gun.r.mins = {-24, -24, -8};
  gun.r.maxs = {24, 24, 48};
  gun.r.contents = gc::kRtcwTrigger;
  gun.r.sv_flags = kRtcwSvUseCurrentOrigin;
  g3::space_link(r.space, gun);
  r.game.guns.push_back(g);
  return true;
}

void rtcw_mounted_finish(RtcwGameRules& r) {
  constexpr int32_t kNoTripod = 2;
  const int32_t gun_hint = r.game.single() ? 9 : 8;
  for (RtcwGunPost& g : r.game.guns) {
    const RtcwSpEntity& e = r.game.sp[size_t(g.entity)];
    if ((e.spawnflags & kNoTripod) != 0 || r.entity_count >= gc::kRtcwEntityWorld) continue;
    g.base = r.entity_count++;
    RtcwEnt& base = ent_of(r, g.base);
    base.s.type = 0;
    base.s.model = rtcw_file_number(r, kRtcwSpTextModels, "models/mapobjects/weapons/mg42b.md3");
    base.s.damage_flags = gun_hint;
    stand(base, vec(e.origin) - sh::Vec3f{0, 0, kLift}, g.rest);
    base.r.mins = {-8, -8, -8};
    base.r.maxs = {8, 8, 48};
    base.r.contents = gc::kRtcwSolid;
    base.r.sv_flags = kRtcwSvUseCurrentOrigin;
    g3::space_link(r.space, base);
  }
}

bool rtcw_mounted_activate(RtcwGameRules& r, int32_t entity, int32_t slot) {
  RtcwGunPost* g = rtcw_gun_at(r.game.guns, entity);
  if (!g || g->hold != RtcwGunHold::kNone || g->wrecked || rtcw_gun_of(r.game.guns, slot))
    return false;
  const gc::RtcwPlayerState& ps = state_of(r, slot);
  const bool scoped = ps.weapon == gc::kRtcwWeaponSniperrifle ||
                      ps.weapon == gc::kRtcwWeaponSnooperscope ||
                      ps.weapon == gc::kRtcwWeaponFg42scope;
  const bool cast = is_cast(r, slot);
  if (scoped || ps.grenade_time_left != 0 || (ps.move_flags & gc::kRtcwFlagDucked) != 0 ||
      in_front(*g, ent_of(r, entity), ent_of(r, slot), cast))
    return false;
  g->hold = RtcwGunHold::kManned;
  g->user = slot;
  g->wanted = g->rest;
  g->strained_at = 0;
  ent_of(r, entity).r.owner = slot;
  if (!cast) rtcw_use_named(r, r.game.sp[size_t(entity)].target, entity, slot);
  return true;
}

void rtcw_mounted_leave(RtcwGameRules& r, int32_t slot) {
  RtcwGunPost* g = rtcw_gun_of(r.game.guns, slot);
  if (!g) return;
  const bool settled = state_of(r, slot).persistant[kRtcwKeptMountedGun] != 0;
  g->hold = settled ? RtcwGunHold::kLeaving : RtcwGunHold::kDropped;
}

void rtcw_mounted_touch(RtcwGameRules& r, int32_t slot) {
  RtcwGunPost* g = rtcw_gun_of(r.game.guns, slot);
  gc::RtcwPlayerState& ps = state_of(r, slot);
  if (!g || ps.stats[gc::kRtcwStatHealth] <= 0) return;
  const RtcwEnt& gun = ent_of(r, g->entity);
  const RtcwEnt& body = ent_of(r, slot);
  if (!g3::space_contact_capsule(r.space, body.r.origin + body.r.mins, body.r.origin + body.r.maxs,
                                 gun))
    return;
  ps.view_locked = 1;
  ps.view_locked_entity = g->entity;
  ps.gun_fx = g->wrecked ? 1 : 0;
  const bool cast = is_cast(r, slot);
  sh::Vec3f want = vec(ps.view_angles);
  bool held = hold_within(want, *g, points_at(gun, r.game.level_time), cast);
  if (cast) held = strains(want, *g, r.game.level_time);
  if (held)
    for (int i = 0; i < 3; ++i) {
      const int32_t turn =
          gc::rtcw_angle_to_short(want[i]) - gc::rtcw_angle_to_short(ps.view_angles[i]);
      ps.delta_angles[i] = (ps.delta_angles[i] + turn) & 65535;
      ps.view_angles[i] = want[i];
    }
  stand_behind(r, *g);
  g->wanted = want;
}

void rtcw_mounted_frame(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  // By number: a round may name other things, but no gun joins the list after the start.
  for (size_t i = 0; i < r.game.guns.size(); ++i) {
    RtcwGunPost& g = r.game.guns[i];
    RtcwEnt& gun = ent_of(r, g.entity);
    rtcw_hush(r, gun);
    if (g.flash >= 0 && now >= g.flash_until) {
      rtcw_give_back(r, g.flash);
      g.flash = -1;
    }
    if (now < g.next_think) continue;
    g.next_think = now + kThinkMs;
    put(gun.s.apos.base, points_at(gun, now));
    if (still_held(r, g))
      follow_user(r, g);
    else
      swing_back(r, g);
    gun.r.angles = vec(gun.s.apos.base);
  }
}

bool rtcw_mounted_part(const RtcwGameRules& r, int32_t entity) {
  return std::any_of(r.game.guns.begin(), r.game.guns.end(), [&](const RtcwGunPost& g) {
    return g.entity == entity || (g.base >= 0 && g.base == entity);
  });
}

bool rtcw_mounted_harm(RtcwGameRules& r, int32_t entity, int32_t damage) {
  for (RtcwGunPost& g : r.game.guns) {
    if (g.entity != entity && (g.base < 0 || g.base != entity)) continue;
    const bool at_gun = g.entity == entity;
    int32_t& health = at_gun ? g.health : g.base_health;
    if (health <= 0 || (at_gun && g.wrecked)) return true;
    health -= damage;
    if (health > 0) return true;
    r.game.single() ? wreck(r, g, entity) : rtcw_match_gun_break(r, g);
    return true;
  }
  return false;
}

bool rtcw_mounted_use(RtcwGameRules& r, int32_t entity) {
  RtcwGunPost* g = rtcw_gun_at(r.game.guns, entity);
  if (!g) return false;
  if (g->user >= 0) r.game.single() ? let_go(r, *g) : rtcw_match_gun_free(r, *g);
  return true;
}

}  // namespace shooters_edge::server
