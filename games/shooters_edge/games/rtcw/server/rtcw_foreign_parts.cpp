// What another game's map does on Return to Castle Wolfenstein's rules (rtcw_foreign_parts.hpp).
//
// ge:summary Another game's map running: approach boxes, lifts, teleporters, trains, pendulums
// ge:keywords rtcw foreign remix approach lift teleport telefrag train corner bobbing pendulum
// ge:skill shooter classic
// ge:test tests/rtcw_foreign_parts_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_foreign_parts.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <utility>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;

constexpr std::string_view kApproach = "approach";
constexpr std::string_view kStart = "team_CTF_";
constexpr std::string_view kBeside = "beside";  // the spot that is laid next to a full one

float number_of(const RtcwSpEntity& e, std::string_view key, float otherwise) {
  const std::string_view text = rtcw_sp_spawn_value(e.pairs, key);
  return text.empty() ? otherwise : std::strtof(std::string(text).c_str(), nullptr);
}
sh::Vec3f vector_of(const RtcwSpEntity& e, std::string_view key) {
  return rtcw_spawn_vector(rtcw_sp_spawn_value(e.pairs, key));
}

bool meet(sh::Vec3f lo, sh::Vec3f hi, sh::Vec3f lo2, sh::Vec3f hi2) {
  return lo.x <= hi2.x && hi.x >= lo2.x && lo.y <= hi2.y && hi.y >= lo2.y && lo.z <= hi2.z &&
         hi.z >= lo2.z;
}

int32_t named(const RtcwGameRules& r, std::string_view name) {
  if (name.empty()) return -1;
  for (const RtcwSpEntity& e : r.game.sp)
    if (e.number >= 0 && g3::same_text(e.target_name, name)) return e.number;
  return -1;
}

sh::Vec3f lower(sh::Vec3f a, sh::Vec3f b) {
  return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
}
sh::Vec3f upper(sh::Vec3f a, sh::Vec3f b) {
  return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
}

// The column over a lift, from where one stands on it below to where one stands on it above.
void over_lift(RtcwApproach& a, const RtcwDoorPart& p) {
  constexpr float kInside = 25, kAbove = 8;
  const float climbs = p.open[2] - p.shut[2];
  a.lo.z = a.hi.z;
  a.hi.z += climbs + kAbove;
  const auto draw_in = [](float& lo, float& hi) {
    const float middle = (lo + hi) / 2;
    const bool narrow = hi - lo <= 2 * kInside;
    lo = narrow ? middle - 1 : lo + kInside;
    hi = narrow ? middle + 1 : hi - kInside;
  };
  draw_in(a.lo.x, a.hi.x);
  draw_in(a.lo.y, a.hi.y);
}

void about_door(RtcwApproach& a, bool thin) {
  constexpr float kNear = 60, kUpright = 8, kThrough = 120;
  sh::Vec3f more{kNear, kNear, kUpright};
  if (thin) {
    const sh::Vec3f size = a.hi - a.lo;
    more = size.x < size.y && size.x < size.z ? sh::Vec3f{kThrough, 0, 0}
           : size.y < size.z                  ? sh::Vec3f{0, kThrough, 0}
                                              : sh::Vec3f{0, 0, kThrough};
  }
  a.lo = a.lo - more;
  a.hi = a.hi + more;
}

// Somebody is in the space of a door or a lift.
void come_near(RtcwGameRules& r, const RtcwApproach& a, sh::Vec3f from) {
  constexpr int32_t kLiftWaits = 1000;
  RtcwDoorPart* door = rtcw_door_of(r.door_parts, a.lead);
  if (door == nullptr) return;
  if (door->state == RtcwDoorState::kShut || (door->state == RtcwDoorState::kShutting && !a.lift)) {
    const float at[3] = {from.x, from.y, from.z};
    rtcw_door_by_map(r.door_parts, r.game.ents.data(), a.lead, at, r.game.level_time);
  } else if (door->state == RtcwDoorState::kOpen && door->shut_at != 0) {
    const int32_t waits = a.lift ? kLiftWaits : door->wait_ms;
    door->shut_at = std::max(door->shut_at, r.game.level_time + waits);
  }
}

// Whoever stands where the body in `slot` now is dies of it.
void clear_ground(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kAll = 100000;
  const RtcwEnt& e = r.game.ents[size_t(slot)];
  for (int32_t other = 0; other < int32_t(r.seats.size()); ++other) {
    const RtcwEnt& o = r.game.ents[size_t(other)];
    if (other == slot || !o.r.linked || !rtcw_is_body(r, other)) continue;
    if (meet(e.r.absmin, e.r.absmax, o.r.absmin, o.r.absmax))
      rtcw_harm(r, {.target = other,
                    .attacker = slot,
                    .at = o.r.origin,
                    .damage = kAll,
                    .cause = gc::kRtcwDeathTelefrag});
  }
}

void teleport(RtcwGameRules& r, int32_t slot, int32_t to) {
  constexpr int32_t kJumped = 0x4;  // turned over: nobody is to draw it on its way
  constexpr int32_t kCarriedMs = 160;
  constexpr float kForward = 400;
  const RtcwEnt& place = r.game.ents[size_t(to)];
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f way = sh::angle_vectors(place.r.angles).forward * kForward;
  for (int i = 0; i < 3; ++i) {
    ps.origin[i] = place.r.origin[i];
    ps.velocity[i] = way[i];
  }
  ps.move_time = kCarriedMs;
  ps.move_flags |= gc::kRtcwFlagTimeKnockback;
  ps.entity_flags ^= kJumped;
  rtcw_turn_view(r, slot, {place.r.angles.x, place.r.angles.y, place.r.angles.z});
  rtcw_show_player(r, slot, true);
  ++r.foreign.teleported;
  clear_ground(r, slot);
}

sh::Vec3f laid_at(const RtcwGameRules& r, const RtcwTrain& t, int32_t corner) {
  const float(&at)[3] = r.game.sp[size_t(corner)].origin;
  return sh::Vec3f{at[0], at[1], at[2]} - t.corner;
}

void rest(RtcwGameRules& r, const RtcwTrain& t, int32_t corner) {
  RtcwEnt& e = r.game.ents[size_t(t.entity)];
  const sh::Vec3f at = laid_at(r, t, corner);
  e.s.pos = {};
  e.s.pos.kind = gc::kRtcwTrStationary;
  e.r.origin = at;
  for (int i = 0; i < 3; ++i) e.s.pos.base[i] = e.s.origin[i] = at[i];
  g3::space_link(r.space, e);
}

void set_out(RtcwGameRules& r, RtcwTrain& t, int32_t from_ms) {
  const RtcwSpEntity& corner = r.game.sp[size_t(t.at)];
  const int32_t next = named(r, corner.target);
  t.leaves_ms = -1;
  if (next < 0) return;
  const sh::Vec3f from = laid_at(r, t, t.at), way = laid_at(r, t, next) - from;
  const float own = number_of(corner, "speed", 0);
  const float ms = sh::length(way) * 1000 / (own > 0 ? own : t.speed);
  gc::RtcwTrajectory& path = r.game.ents[size_t(t.entity)].s.pos;
  path.kind = gc::kRtcwTrLinearStop;
  path.time = from_ms;
  path.duration = std::max(int32_t(ms), 1);
  for (int i = 0; i < 3; ++i) {
    path.base[i] = from[i];
    path.delta[i] = way[i] * 1000 / float(path.duration);
  }
  t.runs = true;
}

void drive(RtcwGameRules& r, RtcwTrain& t) {
  const int32_t now = r.game.level_time;
  if (t.runs) {
    const gc::RtcwTrajectory& path = r.game.ents[size_t(t.entity)].s.pos;
    const int32_t there = path.time + path.duration;
    if (now < there) return;
    t.runs = false;
    t.at = named(r, r.game.sp[size_t(t.at)].target);
    rest(r, t, t.at);
    const float waits = number_of(r.game.sp[size_t(t.at)], "wait", 0);
    if (waits < 0 || std::exchange(t.stops, false)) return;
    // It sets out from when it came, not from the frame that saw it, so its round keeps its time.
    t.leaves_ms = there + int32_t(waits * 1000);
  }
  if (t.leaves_ms >= 0 && now >= t.leaves_ms) set_out(r, t, t.leaves_ms);
}

void swing(RtcwEnt& e, const RtcwSpEntity& of, float gravity) {
  constexpr float kTurn = 6.28318530717958647692f, kShortest = 8;
  const float length = std::max(std::fabs(e.r.mins.z), kShortest);
  const float a_second = std::sqrt(gravity / (3 * length)) / kTurn;
  gc::RtcwTrajectory& path = e.s.apos;
  path.kind = gc::kRtcwTrSine;
  path.duration = int32_t(1000 / a_second);
  path.time = int32_t(float(path.duration) * number_of(of, "phase", 0));
  path.delta[0] = path.delta[1] = 0;
  path.delta[2] = number_of(of, "speed", 30);
}

void bob(RtcwEnt& e, const RtcwSpEntity& of) {
  constexpr int32_t kAlongX = 1, kAlongY = 2;
  gc::RtcwTrajectory& path = e.s.pos;
  path.kind = gc::kRtcwTrSine;
  path.duration = std::max(int32_t(number_of(of, "speed", 4) * 1000), 1);
  path.time = int32_t(float(path.duration) * number_of(of, "phase", 0));
  const int axis = (of.spawnflags & kAlongX) != 0 ? 0 : (of.spawnflags & kAlongY) != 0 ? 1 : 2;
  for (float& d : path.delta) d = 0;
  path.delta[axis] = number_of(of, "height", 32);
}

// A standing body swept through the map as it stands, players and all.
RtcwTrace body_trace(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to) {
  const sh::Vec3f mins{-gc::kRtcwBoxHalf, -gc::kRtcwBoxHalf, gc::kRtcwBoxLow};
  const sh::Vec3f maxs{gc::kRtcwBoxHalf, gc::kRtcwBoxHalf, gc::kRtcwBoxHigh};
  return g3::space_trace(r.space, r.game.ents.data(), from, mins, maxs, to, gc::kRtcwEntityNone,
                         gc::kRtcwSolid | gc::kRtcwPlayerClip);
}

// A start laid for a smaller body than this game's, moved to where this one is clear of the walls;
// false when there is no such place close by.
bool made_clear(const RtcwGameRules& r, sh::Vec3f& at) {
  constexpr float kUps[] = {0, 8, 16}, kAways[] = {0, 4, 8, 12, 16};
  constexpr int kWays = 8;
  for (const float up : kUps)
    for (const float far : kAways)
      for (int way = 0; way < (far == 0 ? 1 : kWays); ++way) {
        const float yaw = 360.0f / kWays * float(way);
        const sh::Vec3f to =
            at + sh::angle_vectors({0, yaw, 0}).forward * far + sh::Vec3f{0, 0, up};
        if (body_trace(r, to, to).start_solid) continue;
        at = to;
        return true;
      }
  return false;
}

}  // namespace

bool rtcw_foreign_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  RtcwEnt& ent = r.game.ents[size_t(e.number)];
  switch (e.spawn) {
    case kRtcwSpawnTriggerTeleport:
      r.foreign.gates.push_back({.entity = e.number,
                                 .boxed = !ent.r.linked,
                                 .lo = vector_of(e, "mins"),
                                 .hi = vector_of(e, "maxs")});
      return true;
    case kRtcwSpawnFuncTrain:
      r.foreign.trains.push_back({.entity = e.number,
                                  .speed = number_of(e, "speed", 100),
                                  .corner = vector_of(e, "corner")});
      return true;
    case kRtcwSpawnFuncBobbing:
      bob(ent, e);
      return true;
    case kRtcwSpawnFuncPendulum:
      swing(ent, e, r.level.gravity);
      return true;
    default:
      return false;
  }
}

void rtcw_foreign_finish(RtcwGameRules& r) {
  std::vector<RtcwSpot> clear;
  for (const RtcwSpot& s : r.spots) {
    clear.push_back(s);
    if (s.class_name.starts_with(kStart) && !made_clear(r, clear.back().origin)) clear.pop_back();
  }
  // Every start of a side in a wall: better those than none.
  for (const std::string_view side : {"team_CTF_red", "team_CTF_blue"})
    if (std::ranges::none_of(clear,
                             [&](const RtcwSpot& s) { return s.class_name.starts_with(side); }))
      for (const RtcwSpot& s : r.spots)
        if (s.class_name.starts_with(side)) clear.push_back(s);
  r.spots = std::move(clear);
  RtcwSpot& beside = r.spots.emplace_back();
  beside.class_name = kBeside;
  constexpr int32_t kWaits = 1;
  for (const RtcwDoorPart& p : r.door_parts.parts) {
    if (p.lead != p.entity) continue;
    const std::string_view how = rtcw_sp_spawn_value(r.game.sp[size_t(p.entity)].pairs, kApproach);
    if (how.empty()) continue;
    RtcwApproach a;
    a.lead = p.entity;
    a.lift = how == "lift";
    a.lo = r.game.ents[size_t(p.entity)].r.absmin;
    a.hi = r.game.ents[size_t(p.entity)].r.absmax;
    for (const RtcwDoorPart* part = &p; part; part = rtcw_door_of(r.door_parts, part->next)) {
      a.lo = lower(a.lo, r.game.ents[size_t(part->entity)].r.absmin);
      a.hi = upper(a.hi, r.game.ents[size_t(part->entity)].r.absmax);
    }
    if (a.lift)
      over_lift(a, p);
    else
      about_door(a, how == "thin");
    r.foreign.approaches.push_back(a);
  }
  for (RtcwTrain& t : r.foreign.trains) {
    const RtcwSpEntity& e = r.game.sp[size_t(t.entity)];
    t.at = named(r, e.target);
    if (t.at < 0) continue;
    rest(r, t, t.at);
    if ((e.spawnflags & kWaits) == 0) t.leaves_ms = r.game.level_time;
  }
}

const RtcwSpot* rtcw_foreign_spot(RtcwGameRules& r, const RtcwSpot* full) {
  if (full == nullptr) return full;
  for (const RtcwSpot& s : r.spots)
    if (s.class_name.starts_with(kStart) && !rtcw_spot_taken(r, s.origin)) return &s;
  const auto beside = std::ranges::find(r.spots, kBeside, &RtcwSpot::class_name);
  if (beside == r.spots.end()) return full;
  constexpr int kWays = 8;
  constexpr float kApart = 2 * gc::kRtcwBoxHalf + 8, kOver = 1, kDown = 100;
  const sh::Vec3f from = full->origin + sh::Vec3f{0, 0, kOver};
  for (int i = 0; i < 2 * kWays; ++i) {
    const float yaw = 360.0f / kWays * float(i % kWays);
    const float far = i < kWays ? kApart : 2 * kApart;
    const sh::Vec3f at = from + sh::angle_vectors({0, yaw, 0}).forward * far;
    if (body_trace(r, from, at).fraction < 1 || rtcw_spot_taken(r, at)) continue;
    if (body_trace(r, at, at - sh::Vec3f{0, 0, kDown}).fraction == 1) continue;  // over an edge
    beside->origin = at;
    beside->angles = full->angles;
    return &*beside;
  }
  return full;
}

void rtcw_foreign_moved(RtcwGameRules& r, int32_t slot) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (ps.stats[gc::kRtcwStatHealth] <= 0 || ps.move_type != gc::kRtcwMoveNormal) return;
  const RtcwEnt& body = r.game.ents[size_t(slot)];
  const sh::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]};
  const sh::Vec3f lo = at + body.r.mins, hi = at + body.r.maxs;
  for (const RtcwApproach& a : r.foreign.approaches)
    if (meet(lo, hi, a.lo, a.hi)) come_near(r, a, at);
  for (const RtcwForeignGate& g : r.foreign.gates) {
    const bool in = g.boxed
                        ? meet(lo, hi, g.lo, g.hi)
                        : g3::space_contact_capsule(r.space, lo, hi, r.game.ents[size_t(g.entity)]);
    if (!in) continue;
    const int32_t to = named(r, r.game.sp[size_t(g.entity)].target);
    if (to >= 0) return teleport(r, slot, to);
  }
}

void rtcw_foreign_frame(RtcwGameRules& r) {
  for (RtcwTrain& t : r.foreign.trains)
    if (t.at >= 0) drive(r, t);
}

bool rtcw_foreign_use(RtcwGameRules& r, int32_t entity) {
  const auto t = std::ranges::find(r.foreign.trains, entity, &RtcwTrain::entity);
  if (t == r.foreign.trains.end()) return false;
  if (t->runs)
    t->stops = !t->stops;
  else if (t->at >= 0)
    t->leaves_ms = r.game.level_time;
  return true;
}

}  // namespace shooters_edge::server
