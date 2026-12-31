// Return to Castle Wolfenstein's chairs, and what they share with its barrels
// (rtcw_game_furniture.hpp).
//
// ge:summary Return to Castle Wolfenstein's furniture: spawn, shove, carry, throw, land, break
// ge:keywords rtcw props_chair chair barrel furniture push carry throw catch break shards
// ge:skill shooter
// ge:test tests/rtcw_game_furniture_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_furniture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/angles.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_barrels.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;
using State = RtcwFurnitureState;

namespace {

constexpr int32_t kTypeMover = 4, kNobody = gc::kRtcwEntityNone;
constexpr int32_t kStepMs = 50, kFrameMs = 100;

constexpr std::string_view kCreak = "sound/world/chaircreak.wav",
                           kThrow = "sound/props/throw/chairthudgrunt.wav",
                           kThud = "sound/props/chair/chairthud.wav",
                           kBoards = "sound/world/boardbreak.wav",
                           kChairMetal = "sound/world/metal_chair_break.wav",
                           kMetal = "sound/world/metalbreak.wav";

// What the classes differ in.
struct Kind {
  RtcwSpawnClass spawn = kRtcwSpawnNone;
  std::string_view model;
  RtcwStuff stuff = RtcwStuff::kWood;
  int32_t held_frame = 23, last_frame = 20;
};
constexpr std::array<Kind, 5> kChairs = {
    {{kRtcwSpawnPropsChair, "models/furniture/chair/chair_office3.md3", RtcwStuff::kMetal, 28, 27},
     {kRtcwSpawnPropsChairHiback, "models/furniture/chair/hiback5.md3"},
     {kRtcwSpawnPropsChairSide, "models/furniture/chair/sidechair3.md3"},
     {kRtcwSpawnPropsChairChat, "models/furniture/chair/chair_chat.md3"},
     {kRtcwSpawnPropsChairChatarm, "models/furniture/chair/chair_chatarm.md3"}}};

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }

const RtcwFurniture* find(const RtcwGameRules& r, int32_t entity) {
  for (const RtcwFurniture& f : r.furnishings.all)
    if (f.entity == entity && f.state != State::kGone) return &f;
  return nullptr;
}
RtcwFurniture* find(RtcwGameRules& r, int32_t entity) {
  return const_cast<RtcwFurniture*>(find(std::as_const(r), entity));
}

bool whole(const RtcwFurniture& f) { return f.state != State::kBroken && f.state != State::kGone; }

void sound(RtcwGameRules& r, RtcwEnt& e, std::string_view name) {
  rtcw_tell_on(r, e, kRtcwSpEventSound, rtcw_file_number(r, kRtcwSpTextSounds, name));
}

// At rest at `at`, its path with it.
void rest(RtcwEnt& e, sh::Vec3f at) {
  e.s.pos = {};
  for (int i = 0; i < 3; ++i) e.s.pos.base[i] = at[i];
  e.r.origin = at;
}

sh::Vec3f place_at(const RtcwEnt& e, int32_t ms) {
  float at[3];
  rtcw_path_at(e.s.pos, ms, at);
  return {at[0], at[1], at[2]};
}

// The box of `e` a hair off the floor, moved from one place to another past everything solid to a
// shot.
RtcwTrace slide(const RtcwGameRules& r, const RtcwEnt& e, sh::Vec3f from, sh::Vec3f to) {
  const sh::Vec3f mins = e.r.mins + sh::Vec3f{0, 0, 1};
  return g3::space_trace(r.space, r.game.ents.data(), from, mins, e.r.maxs, to, e.s.number,
                         gc::rtcw_mask_shot(true));
}

void feel_ground(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr float kUnder = 4;
  const RtcwEnt& e = ent_of(r, f.entity);
  const RtcwTrace down = g3::space_trace(r.space, r.game.ents.data(), e.r.origin, e.r.mins,
                                         e.r.maxs, e.r.origin - sh::Vec3f{0, 0, kUnder}, f.entity,
                                         gc::rtcw_mask_missile_shot(true));
  f.ground = down.fraction == 1 ? kNobody : down.entity;
}

// --- carried ------------------------------------------------------------------------------------

// Whether the player in `slot` has a hand for a chair.
bool hand_free(const RtcwGameRules& r, int32_t slot) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (ps.stats[gc::kRtcwStatHealth] <= 0) return false;
  switch (ps.weapon) {
    case gc::kRtcwWeaponNone:
    case gc::kRtcwWeaponKnife:
    case gc::kRtcwWeaponLuger:
    case gc::kRtcwWeaponColt:
    case gc::kRtcwWeaponSilencer:
    case gc::kRtcwWeaponGrenadeLauncher:
    case gc::kRtcwWeaponGrenadePineapple:
      return true;
    default:
      return false;
  }
}

void take_up(RtcwGameRules& r, RtcwFurniture& f, int32_t slot) {
  f.state = State::kCarried;
  f.released = false;
  f.met = -1;
  f.due_ms = r.game.level_time + kStepMs;
  r.furnishings.carried = f.entity;
  r.game.clients[size_t(slot)].entity_flags |= kRtcwFlagCarries;
  RtcwEnt& e = ent_of(r, f.entity);
  e.r.owner = slot;
  e.s.type = kTypeMover;
}

// The bearer's hand empty again.
void lose(RtcwGameRules& r, const RtcwFurniture& f) {
  if (r.furnishings.carried != f.entity) return;
  r.furnishings.carried = -1;
  const int32_t slot = r.game.ents[size_t(f.entity)].r.owner;
  if (slot >= 0 && slot < kRtcwGameClients)
    r.game.clients[size_t(slot)].entity_flags &= ~kRtcwFlagCarries;
}

void carry(RtcwGameRules& r, RtcwFurniture& f) {
  RtcwEnt& e = ent_of(r, f.entity);
  const int32_t slot = e.r.owner;
  rest(e, r.game.ents[size_t(slot)].r.origin);
  e.r.angles = {0, r.game.clients[size_t(slot)].view_angles[1], 0};
  e.s.apos.base[1] = e.r.angles.y;
  e.s.type = rtcw_type_of(r, kRtcwTypeCarried);
  e.s.other_entity = slot + 1;
  e.s.frame = f.held_frame;
  e.s.density = std::max(e.s.density, 1);
  g3::space_link(r.space, e);
}

void throw_it(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr float kAhead = 250, kUp = 100, kUpEither = 25;
  RtcwEnt& e = ent_of(r, f.entity);
  const int32_t slot = e.r.owner;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  sound(r, r.game.ents[size_t(slot)], kThrow);
  sh::Vec3f goes =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]}).forward * kAhead;
  goes.z += kUp + float(ge::core::range(r.dice, -1, 1)) * kUpEither;
  f.left = e.r.origin;
  f.state = State::kFlies;
  f.ground = kNobody;
  f.met = -1;
  f.due_ms = r.game.level_time + kFrameMs;
  e.s.type = 0;
  e.s.frame = e.s.density = 0;
  e.s.other_entity = gc::kRtcwEntityWorld;
  e.r.angles = {0, ps.view_angles[1], 0};
  e.s.apos = {};
  e.s.apos.base[1] = e.r.angles.y;
  e.s.pos.kind = gc::kRtcwTrGravity;
  e.s.pos.time = r.game.level_time;
  for (int i = 0; i < 3; ++i) {
    e.s.pos.base[i] = ps.origin[i];
    e.s.pos.delta[i] = goes[i];
    e.s.origin2[i] = f.left[i];
  }
  g3::space_link(r.space, e);
}

// --- broken -------------------------------------------------------------------------------------

void come_apart(RtcwGameRules& r, RtcwFurniture& f, int32_t by) {
  RtcwEnt& e = ent_of(r, f.entity);
  lose(r, f);
  ++r.furnishings.broken;
  f.state = State::kBroken;
  f.due_ms = r.game.level_time + kFrameMs;
  e.r.contents = 0;
  e.s.type = 0;
  if (f.barrel) {
    f.dealt_by = by;
    sound(r, e, kMetal);
    rtcw_barrel_bursts(r, f);
  } else if (f.stuff == RtcwStuff::kWood) {
    sound(r, e, kBoards);
  } else if (f.stuff == RtcwStuff::kMetal) {
    sound(r, e, kChairMetal);
  }
  rtcw_tell_shards(r, f, by);
  g3::space_link(r.space, e);
}

void leave(RtcwGameRules& r, RtcwFurniture& f) {
  lose(r, f);
  f.state = State::kGone;
  g3::space_unlink(r.space, ent_of(r, f.entity));
  r.game.sp[size_t(f.entity)] = {};
}

// One more frame of falling to pieces; past the last it is over with.
void fall_to_pieces(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr int32_t kLiesMs = 2000, kBarrelLiesMs = 25000;
  RtcwEnt& e = ent_of(r, f.entity);
  const int32_t now = r.game.level_time;
  if (e.s.time2 != 0) {
    leave(r, f);
    return;
  }
  if (e.s.frame < f.frames) {
    ++e.s.frame;
    f.due_ms = now + kStepMs;
    if (f.barrel) rtcw_barrel_driven(r, f);
    return;
  }
  e.s.frame = f.frames;
  f.due_ms = now + (f.barrel ? kBarrelLiesMs : kLiesMs);
  e.s.time2 = f.due_ms;
  if (f.barrel) return;
  e.s.time = now;
  const std::string names = r.game.sp[size_t(f.entity)].target;
  rtcw_use_named(r, names, f.entity, -1);
}

// --- standing and flying ------------------------------------------------------------------------

// A chair shoved goes on by itself, further each step, until its time is up or something stops it.
void slide_on(RtcwGameRules& r, RtcwEnt& e) {
  if (e.s.pos.kind != gc::kRtcwTrLinear) return;
  const int32_t now = r.game.level_time;
  const sh::Vec3f to = place_at(e, now);
  const bool clear = slide(r, e, e.r.origin, to).fraction == 1;
  if (!clear || now > e.s.pos.duration) {
    rest(e, clear ? to : e.r.origin);
    return;
  }
  e.r.origin = to;
  for (int i = 0; i < 3; ++i) e.s.pos.base[i] = to[i];
}

void stand(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr float kDrops = 200;
  RtcwEnt& e = ent_of(r, f.entity);
  slide_on(r, e);
  if (f.ground == kNobody) {
    // What fell by itself was thrown from nowhere, and so breaks as after a long flight; a barrel
    // that has fallen is no more than a chair.
    f.state = State::kFlies;
    f.left = {};
    f.met = -1;
    f.barrel = false;
    e.r.owner = kNobody;
    e.s.pos.kind = gc::kRtcwTrGravity;
    e.s.pos.time = r.game.level_time;
    e.s.pos.delta[2] -= kDrops;
  }
  feel_ground(r, f);
  if (f.state == State::kFlies) f.ground = kNobody;
  f.due_ms = r.game.level_time + kStepMs;
  g3::space_link(r.space, e);
  if (f.barrel && f.slick) rtcw_barrel_slips(r, f);
}

// Down again: caught, or standing, or broken by the fall.
void land(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr float kFar = 256;
  RtcwEnt& e = ent_of(r, f.entity);
  sound(r, e, kThud);
  bool breaks = sh::length(e.r.origin - f.left) > kFar;
  const RtcwTrace in =
      g3::space_trace(r.space, r.game.ents.data(), e.r.origin, e.r.mins, e.r.maxs,
                      e.r.origin + sh::Vec3f{0, 0, 1}, f.entity, gc::rtcw_mask_shot(true));
  if (in.start_solid) {
    if (in.entity == 0 && r.furnishings.carried < 0 && hand_free(r, 0)) {
      take_up(r, f, 0);
      g3::space_link(r.space, e);
      return;
    }
    breaks = true;
  }
  f.state = State::kStands;
  f.due_ms = r.game.level_time + kFrameMs;
  e.s.type = kTypeMover;
  e.r.owner = kNobody;
  if (breaks) come_apart(r, f, f.entity);
}

// What it met in the air is hurt a little, and it is over with the chair.
void in_the_air(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr int32_t kBump = 5;
  f.due_ms = r.game.level_time + kFrameMs;
  if (f.met <= 0) return;
  if (rtcw_is_body(r, f.met))
    rtcw_harm(r, {.target = f.met,
                  .attacker = 0,
                  .at = ent_of(r, f.entity).r.origin,
                  .damage = kBump,
                  .cause = gc::kRtcwDeathCrush,
                  .inflictor = f.entity});
  else
    rtcw_break_harm(r, f.met, 0, kBump, gc::kRtcwDeathCrush);
  if (whole(f)) come_apart(r, f, f.entity);
}

bool can_be_hurt(const RtcwGameRules& r, int32_t entity) {
  return rtcw_is_body(r, entity) || rtcw_break_frail(r, entity);
}

void bounce(RtcwGameRules& r, RtcwFurniture& f, RtcwTrace hit) {
  constexpr float kKeeps = 0.2f, kRests = 40;
  RtcwEnt& e = ent_of(r, f.entity);
  const int32_t was = r.game.previous_time, now = r.game.level_time;
  const sh::Vec3f came = rtcw_path_rate_at(e.s.pos, was + int32_t(float(now - was) * hit.fraction));
  const sh::Vec3f goes = (came - hit.normal * (2 * sh::dot(came, hit.normal))) * kKeeps;
  if (hit.normal.z > 0 && goes.z < kRests) {
    hit.end.z += 1;
    rest(e, {std::trunc(hit.end.x), std::trunc(hit.end.y), std::trunc(hit.end.z)});
    f.ground = hit.entity;
    return;
  }
  e.r.origin = e.r.origin + hit.normal;
  e.s.pos.time = now;
  for (int i = 0; i < 3; ++i) {
    e.s.pos.base[i] = e.r.origin[i];
    e.s.pos.delta[i] = goes[i];
  }
}

void fly(RtcwGameRules& r, RtcwFurniture& f) {
  RtcwEnt& e = ent_of(r, f.entity);
  RtcwTrace hit;
  hit.fraction = 1;
  if (f.ground == kNobody) {
    const sh::Vec3f to = place_at(e, r.game.level_time);
    const RtcwTrace met =
        g3::space_trace(r.space, r.game.ents.data(), e.r.origin, e.r.mins, e.r.maxs,
                        to + sh::Vec3f{0, 0, 1}, e.r.owner, gc::rtcw_mask_shot(true));
    if (met.entity != f.entity && can_be_hurt(r, met.entity)) f.met = met.entity;
    const bool thrown = e.r.owner < kRtcwGameClients;
    if (thrown && met.start_solid && met.entity != e.r.owner && met.entity != f.entity) {
      come_apart(r, f, f.entity);
      return;
    }
    if ((met.surface_flags & 0x10) != 0) {  // the sky
      leave(r, f);
      return;
    }
    hit = g3::space_trace(r.space, r.game.ents.data(), e.r.origin, e.r.mins, e.r.maxs, to,
                          e.r.owner, gc::kRtcwSolid | gc::kRtcwMissileClip);
    e.r.origin = hit.end;
    if (hit.start_solid) hit.fraction = 0;
    g3::space_link(r.space, e);
  }
  if (r.game.level_time >= f.due_ms) {
    if (f.ground == kNobody)
      in_the_air(r, f);
    else
      land(r, f);
    if (f.state != State::kFlies) return;
  }
  if (hit.fraction < 1) bounce(r, f, hit);
}

int32_t whole_of(const RtcwSpEntity& e, std::string_view key, int32_t otherwise) {
  const std::string_view text = rtcw_sp_spawn_value(e.pairs, key);
  return text.empty() ? otherwise : std::atoi(std::string(text).c_str());
}

// A chair walked into by the client in `slot`.
void shove(RtcwGameRules& r, RtcwFurniture& f, int32_t slot) {
  constexpr float kOnTop = 25, kSpeed = 128, kRoom = 32, kRaised = 8;
  constexpr int32_t kForMs = 100, kQuietMs = 1000, kQuietMore = 200, kTrampled = 100;
  RtcwEnt& e = ent_of(r, f.entity);
  const RtcwEnt& body = r.game.ents[size_t(slot)];
  if (body.r.origin.z > e.r.origin.z + kOnTop) return;
  const sh::Vec3f way = sh::angle_vectors({0, g3::yaw_of(e.r.origin - body.r.origin), 0}).forward;
  const sh::Vec3f from = e.r.origin + sh::Vec3f{0, 0, kRaised};
  const bool goes = slide(r, e, from, from + way * kRoom).fraction == 1;
  if (goes) {
    rest(e, e.r.origin);
    e.s.pos.kind = gc::kRtcwTrLinear;
    e.s.pos.time = r.game.level_time;
    e.s.pos.duration = r.game.level_time + kForMs;
    for (int i = 0; i < 3; ++i) e.s.pos.delta[i] = way[i] * kSpeed;
  }
  if ((body.r.sv_flags & kRtcwSvCast) != 0) {
    f.dealt = kTrampled;
    come_apart(r, f, slot);
    return;
  }
  feel_ground(r, f);
  if (!goes || r.game.level_time <= f.creaks_ms) return;
  sound(r, e, kCreak);
  f.creaks_ms = r.game.level_time + kQuietMs + ge::core::int_in(r.dice, 0, kQuietMore - 1);
}

}  // namespace

bool rtcw_furniture_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr float kChairHalf = 12, kChairHigh = 48, kBarrelHalf = 13, kBarrelHigh = 36;
  constexpr int32_t kChairHealth = 10, kBarrelHealth = 20, kChairShards = 5, kBarrelShards = 10,
                    kBarrelFrames = 14, kSmokes = 1, kOil = 4;
  if (e.spawn == kRtcwSpawnPropsFireColumn) {
    r.furnishings.columns.push_back({e.number});
    return true;
  }
  const Kind* const past = kChairs.data() + kChairs.size();
  const Kind* const kind =
      std::find_if(kChairs.data(), past,  // pointers: iterators vary by library
                   [&](const Kind& k) { return k.spawn == e.spawn; });
  RtcwFurniture f;
  f.entity = e.number;
  f.barrel = e.spawn == kRtcwSpawnPropsFlamebarrel;
  if (kind == past && !f.barrel) return false;
  std::string_view model;
  if (f.barrel) {
    model = (e.spawnflags & kOil) != 0      ? "models/furniture/barrel/barrel_c.md3"
            : (e.spawnflags & kSmokes) != 0 ? "models/furniture/barrel/barrel_d.md3"
                                            : "models/furniture/barrel/barrel_b.md3";
    f.stuff = RtcwStuff::kMetal;
    f.frames = kBarrelFrames;
  } else {
    // The office chair is always itself; the others may wear a model of the map's.
    const bool own = kind != kChairs.data() && !e.model.empty();
    model = own ? std::string_view(e.model) : kind->model;
    f.stuff = e.count != 0 ? RtcwStuff(e.count) : kind->stuff;
    f.held_frame = kind->held_frame;
    f.frames = kind->last_frame;
  }
  f.shards = whole_of(e, "mass", f.barrel ? kBarrelShards : kChairShards);
  f.health = e.health != 0 ? e.health : f.barrel ? kBarrelHealth : kChairHealth;
  f.due_ms = r.game.level_time + kFrameMs;
  r.game.sp[size_t(e.number)].health = f.health;  // the characters shoot at what has some

  RtcwEnt& ent = ent_of(r, e.number);
  const float half = f.barrel ? kBarrelHalf : kChairHalf;
  ent.s.type = kTypeMover;
  ent.s.model = rtcw_file_number(r, kRtcwSpTextModels, model);
  ent.r.contents = gc::kRtcwSolid;
  ent.r.mins = {-half, -half, 0};
  ent.r.maxs = {half, half, f.barrel ? kBarrelHigh : kChairHigh};
  ent.r.owner = kNobody;
  rest(ent, {e.origin[0], e.origin[1], e.origin[2]});
  ent.r.angles = {e.angles[0], e.angles[1], e.angles[2]};
  std::copy_n(e.angles, 3, ent.s.apos.base);
  g3::space_link(r.space, ent);
  r.furnishings.all.push_back(f);
  return true;
}

bool rtcw_is_furniture(const RtcwGameRules& r, int32_t entity) {
  return find(r, entity) != nullptr;
}

bool rtcw_furniture_frail(const RtcwGameRules& r, int32_t entity) {
  const RtcwFurniture* f = find(r, entity);
  return f && whole(*f);
}

bool rtcw_furniture_harm(RtcwGameRules& r, int32_t entity, int32_t by, int32_t damage) {
  RtcwFurniture* f = find(r, entity);
  if (!f) return false;
  if (!whole(*f)) return true;
  f->health -= damage;
  f->dealt = damage;
  if (f->health <= 0)
    come_apart(r, *f, by);
  else if (f->barrel)
    rtcw_barrel_leaks(r, *f);
  return true;
}

void rtcw_furniture_moved(RtcwGameRules& r, int32_t slot, const std::vector<int32_t>& touched) {
  for (const int32_t entity : touched) {
    RtcwFurniture* f = find(r, entity);
    if (f && !f->barrel && f->state == State::kStands) shove(r, *f, slot);
  }
  // Nobody rides a lift on a chair: it breaks under a player who tries.
  if (slot != 0) return;
  RtcwFurniture* under = find(r, r.game.clients[0].ground_entity);
  if (!under || under->barrel || !whole(*under)) return;
  const int32_t on = under->ground;
  if (on >= kRtcwGameClients && size_t(on) < r.game.sp.size() &&
      r.game.sp[size_t(on)].spawn == kRtcwSpawnScriptMover)
    come_apart(r, *under, slot);
}

bool rtcw_furniture_ahead(RtcwGameRules& r, const RtcwTrace& ahead, int32_t slot) {
  constexpr float kRaised = 24, kOut = 17, kRoom = 32;
  if (RtcwFurniture* held = find(r, r.furnishings.carried)) {
    const int32_t in_reach =
        ahead.entity < gc::kRtcwEntityWorld ? ent_of(r, ahead.entity).r.contents : gc::kRtcwSolid;
    if (ahead.fraction < 1 && (in_reach & gc::kRtcwSolid) != 0) return false;
    const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
    const RtcwEnt& body = r.game.ents[size_t(slot)];
    const sh::Vec3f way =
        sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]}).forward;
    const sh::Vec3f from = body.r.origin + sh::Vec3f{0, 0, kRaised} + way * kOut;
    const RtcwTrace room =
        g3::space_trace(r.space, r.game.ents.data(), from, body.r.mins, body.r.maxs,
                        from + way * kRoom, slot, gc::rtcw_mask_missile_shot(true));
    if (room.start_solid || room.fraction < 1) return false;
    rtcw_furniture_let_go(r);
    held->released = true;
    return true;
  }
  RtcwFurniture* f = find(r, ahead.entity);
  if (!f || f->barrel || f->state != State::kStands) return false;
  const bool reloads = r.game.clients[size_t(slot)].weapon_state == gc::kRtcwSpHandsReloading;
  if (ent_of(r, f->entity).s.pos.kind == gc::kRtcwTrStationary && hand_free(r, slot) && !reloads)
    take_up(r, *f, slot);
  return true;
}

void rtcw_furniture_swing(RtcwGameRules& r, int32_t frame) {
  constexpr int32_t kLast = 12;
  if (r.furnishings.carried >= 0)
    ent_of(r, r.furnishings.carried).s.density = frame > kLast ? 1 : frame;
}

void rtcw_furniture_let_go(RtcwGameRules& r) {
  RtcwFurniture* f = find(r, r.furnishings.carried);
  if (!f) return;
  lose(r, *f);
  f->released = true;
}

bool rtcw_furniture_use(RtcwGameRules& r, int32_t entity) {
  for (RtcwFireColumn& c : r.furnishings.columns) {
    if (c.entity != entity) continue;
    c.wanted = true;
    return true;
  }
  return rtcw_is_furniture(r, entity);
}

void rtcw_tell_shards(RtcwGameRules& r, const RtcwFurniture& f, int32_t by) {
  constexpr float kRaised = 32;
  const RtcwEnt& e = r.game.ents[size_t(f.entity)];
  sh::Vec3f way{0, 0, 1};
  if (by >= 0) {
    way = e.r.origin - r.game.ents[size_t(by)].r.origin;
    sh::normalize(way);
  }
  const float to[3] = {way.x, way.y, way.z};
  const sh::Vec3f turned = e.r.angles;
  RtcwEnt& told = rtcw_tell(r, e.r.origin + sh::Vec3f{0, 0, kRaised}, kRtcwSpEventShards);
  told.s.event_parm = gc::protocol::direction_index(to);
  told.s.density = int32_t(f.stuff);
  told.s.frame = f.shards;
  for (int i = 0; i < 3; ++i) told.s.apos.base[i] = turned[i];
}

void rtcw_furniture_frame(RtcwGameRules& r) {
  // Nothing joins the list after the start, so what breaks here may break others.
  for (RtcwFurniture& f : r.furnishings.all) {
    if (f.state == State::kGone) continue;
    rtcw_hush(r, ent_of(r, f.entity));
    if (f.state == State::kFlies) {
      fly(r, f);
      continue;
    }
    if (f.state == State::kBroken && f.barrel) rtcw_barrel_goes_on(r, f);
    if (r.game.level_time < f.due_ms) continue;
    if (f.state == State::kStands) {
      stand(r, f);
    } else if (f.state == State::kBroken) {
      fall_to_pieces(r, f);
    } else if (f.released) {
      f.released = false;
      throw_it(r, f);
    } else {
      f.due_ms = r.game.level_time + kStepMs;
      carry(r, f);
    }
  }
  rtcw_fire_columns_frame(r);
}

}  // namespace shooters_edge::server
