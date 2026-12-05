// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bots moving along their ways (q3_bot_move.hpp): the next way chosen, the
// hands for each kind of way on the ground and in the air, blocked and stood-on entities, the
// look ahead along the route. One `Mover` carries a bot's frame through it all.
//
// ge:summary Quake III Arena's bots moving: the next way, the hands of each kind, blocked checks
// ge:keywords q3 bot-move travel-walk travel-jump travel-elevator travel-func-bob gap-distance
// ge:keywords barrier-jump air-control avoid-ways
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_bot_move.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_player_entity.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;

constexpr int32_t kSolidMask = gc::kQ3Solid | gc::kQ3PlayerClip;
constexpr int32_t kLiquids = gc::kQ3Lava | gc::kQ3Slime | gc::kQ3Water;
constexpr float kAvoidFor = 6;  // seconds a way given up on is avoided
constexpr int32_t kAvoidTries = 4, kMostSpots = 32;
constexpr sh::Vec3f kUp{0, 0, 1};

sh::Vec3f flat_to(sh::Vec3f to, sh::Vec3f from) { return {to.x - from.x, to.y - from.y, 0}; }

float length_sq(sh::Vec3f v) { return sh::dot(v, v); }

// The angle from `b` to `a` in degrees, the short way round.
float turn_between(float a, float b) {
  float d = a - b;
  if (a > b) {
    if (d > 180.0f) d -= 360.0f;
  } else if (d < -180.0f) {
    d += 360.0f;
  }
  return d;
}

int32_t kind_of(const Q3AasWay& w) { return w.kind & kQ3TravelKindMask; }
bool is(const Q3AasWay& w, Q3Travel t) { return kind_of(w) == static_cast<int32_t>(t); }

// The kinds of way whose middle stretch an avoid spot is also checked against.
bool checks_between(int32_t kind) {
  switch (static_cast<Q3Travel>(kind)) {
    case Q3Travel::walk_off_ledge:
    case Q3Travel::jump:
    case Q3Travel::teleport:
    case Q3Travel::elevator:
    case Q3Travel::grapple:
    case Q3Travel::rocket_jump:
    case Q3Travel::bfg_jump:
    case Q3Travel::jump_pad:
    case Q3Travel::func_bob:
      return false;
    default:
      return true;
  }
}

// Seconds a way is kept before the bot chooses again.
float keep_for(int32_t kind) {
  switch (static_cast<Q3Travel>(kind)) {
    case Q3Travel::ladder:
    case Q3Travel::rocket_jump:
    case Q3Travel::bfg_jump:
      return 6;
    case Q3Travel::elevator:
    case Q3Travel::jump_pad:
    case Q3Travel::func_bob:
      return 10;
    case Q3Travel::grapple:
      return 8;
    case Q3Travel::walk:
    case Q3Travel::crouch:
    case Q3Travel::barrier_jump:
    case Q3Travel::walk_off_ledge:
    case Q3Travel::jump:
    case Q3Travel::swim:
    case Q3Travel::water_jump:
    case Q3Travel::teleport:
      return 5;
    default:
      return 8;
  }
}

// The squared distance from `p` to the segment `a`..`b`.
float segment_distance_sq(sh::Vec3f p, sh::Vec3f a, sh::Vec3f b) {
  sh::Vec3f along = b - a;
  sh::normalize(along);
  const sh::Vec3f foot = sh::mad(a, sh::dot(p - a, along), along);
  for (int j = 0; j < 3; ++j) {
    const bool outside = (foot[j] > a[j] && foot[j] > b[j]) || (foot[j] < a[j] && foot[j] < b[j]);
    if (!outside) continue;
    const bool nearer_a = std::fabs(foot[j] - a[j]) < std::fabs(foot[j] - b[j]);
    return length_sq(p - (nearer_a ? a : b));
  }
  return length_sq(p - foot);
}

// One bot's frame through the moving: the library, its state and its hands.
struct Mover {
  Q3BotLib& lib;
  Q3BotMoveState& ms;
  const Q3Aas& aas;
  Q3BotHands& hands;

  Mover(Q3BotLib& l, Q3BotMoveState& m)
      : lib(l), ms(m), aas(*l.aas), hands(l.hands[static_cast<size_t>(m.client)]) {}

  float random() { return static_cast<float>(ge::core::next(lib.rng)); }
  float crandom() { return 2.0f * (random() - 0.5f); }

  void move(sh::Vec3f dir, float speed) { q3_bot_move(hands, dir, speed); }
  void act(int32_t bit) { q3_bot_act(hands, bit); }

  const Q3AasWay& way(int32_t n) const {
    static const Q3AasWay none{};
    return n > 0 && static_cast<size_t>(n) < aas.ways.size() ? aas.ways[static_cast<size_t>(n)]
                                                             : none;
  }
  const Q3AasAreaSettings& settings(int32_t area) const {
    static const Q3AasAreaSettings none{};
    return area > 0 && static_cast<size_t>(area) < aas.settings.size()
               ? aas.settings[static_cast<size_t>(area)]
               : none;
  }
  bool has_ways(int32_t area) const { return settings(area).way_count > 0; }

  Q3AasWorldHit trace(sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to, int32_t pass,
                      int32_t mask) const {
    Q3AasWorldHit hit;
    hit.end = to;
    if (lib.world.trace) lib.world.trace(lib.world.context, from, mins, maxs, to, pass, mask, hit);
    return hit;
  }
  int32_t contents(sh::Vec3f p) const {
    return lib.world.contents ? lib.world.contents(lib.world.context, p) : 0;
  }
  Q3AasHit body_line(sh::Vec3f from, sh::Vec3f to, int32_t presence, int32_t pass) const {
    return q3_aas_trace(aas, from, to, presence, &lib.links, pass);
  }

  // --- movers -----------------------------------------------------------------------------

  static int32_t model_of(const Q3AasWay& w) { return w.face & 0xFFFF; }
  const Q3BotModel& model(int32_t n) const {
    static const Q3BotModel none{};
    return n >= 0 && static_cast<size_t>(n) < lib.models.size() ? lib.models[static_cast<size_t>(n)]
                                                                : none;
  }
  bool mover_origin(int32_t n, sh::Vec3f& at) const {
    return lib.mover_origin && lib.mover_origin(lib.world.context, n, at);
  }
  int32_t entity_model(int32_t e) const {
    return lib.entity_model ? lib.entity_model(lib.world.context, e) : 0;
  }

  // Whether the bot stands on the way's mover.
  bool on_mover(const Q3AasWay& w) const {
    const int32_t n = model_of(w);
    const Q3BotModel& m = model(n);
    sh::Vec3f at;
    if (!mover_origin(n, at)) return false;
    for (int i = 0; i < 2; ++i) {
      if (ms.origin[i] > at[i] + m.maxs[i] + 16) return false;
      if (ms.origin[i] < at[i] + m.mins[i] - 16) return false;
    }
    const sh::Vec3f from{ms.origin.x, ms.origin.y, ms.origin.z + 24};
    const sh::Vec3f to{ms.origin.x, ms.origin.y, ms.origin.z - 48};
    const Q3AasWorldHit hit = trace(from, {-16, -16, -8}, {16, 16, 8}, to, ms.entity, kSolidMask);
    return !hit.start_solid && !hit.all_solid && hit.entity != kQ3AasNoEntity &&
           entity_model(hit.entity) == n;
  }
  // Whether the mover's top is below the way's start (the plat is down).
  bool mover_down(const Q3AasWay& w) const {
    const int32_t n = model_of(w);
    sh::Vec3f at;
    if (!mover_origin(n, at)) return false;
    return at.z + model(n).maxs.z < w.start.z;
  }
  // The middle of the mover at the height of the way's start.
  sh::Vec3f mover_bottom(const Q3AasWay& w) const {
    const int32_t n = model_of(w);
    const Q3BotModel& m = model(n);
    sh::Vec3f at{};
    mover_origin(n, at);
    sh::Vec3f c = sh::mad(at, 0.5f, m.mins + m.maxs);
    c.z = w.start.z;
    return c;
  }
  // A bobbing platform's two ends along its axis, and where its middle is now.
  void bob_ends(const Q3AasWay& w, sh::Vec3f& start, sh::Vec3f& end, sh::Vec3f& now) const {
    const int32_t n = model_of(w);
    if (!mover_origin(n, now)) {
      start = end = {};
      return;
    }
    const Q3BotModel& m = model(n);
    const sh::Vec3f mid = (m.mins + m.maxs) * 0.5f;
    start = end = mid;
    const int32_t flags = w.face >> 16;
    const auto signed16 = [](int32_t v) { return static_cast<float>(static_cast<int16_t>(v)); };
    const float a = signed16(w.edge >> 16), b = signed16(w.edge & 0xFFFF);
    const int axis = (flags & 1) ? 0 : (flags & 2) ? 1 : 2;
    start[axis] = a;
    end[axis] = b;
    for (int i = 0; i < 3; ++i) now[i] = i == axis ? now[i] + mid[i] : mid[i];
  }

  // --- places -----------------------------------------------------------------------------

  // Distance ahead to a drop deeper than a step that the bot would fall into (0: none within
  // 100 units; 1 when there is no floor right below).
  float gap_distance(sh::Vec3f origin, sh::Vec3f dir, int32_t pass) const {
    const Q3AasHit below =
        body_line(origin, {origin.x, origin.y, origin.z - 60}, kQ3AasPresenceCrouch, pass);
    if (below.fraction >= 1) return 1;
    float floor = below.end.z + 1;
    for (float d = 8; d <= 100; d += 8) {
      sh::Vec3f from = sh::mad(origin, d, dir);
      from.z = floor + 24;
      const sh::Vec3f to{from.x, from.y, from.z - (48 + lib.barrier)};
      const Q3AasHit hit = body_line(from, to, kQ3AasPresenceCrouch, pass);
      if (hit.start_solid) continue;
      if (hit.end.z < floor - lib.step - 8) {
        if (contents(hit.end - sh::Vec3f{0, 0, 20}) & gc::kQ3Water) break;
        return d;
      }
      floor = hit.end.z;
    }
    return 0;
  }

  // A barrier ahead the bot can jump onto: jumps towards it and answers true.
  bool barrier_jump(sh::Vec3f dir, float speed) {
    const sh::Vec3f top{ms.origin.x, ms.origin.y, ms.origin.z + lib.barrier};
    Q3AasHit up = body_line(ms.origin, top, kQ3AasPresenceStand, ms.entity);
    if (up.start_solid || up.end.z - ms.origin.z < lib.step) return false;
    sh::Vec3f flat{dir.x, dir.y, 0};
    sh::normalize(flat);
    sh::Vec3f over = sh::mad(ms.origin, ms.think_time * speed * 0.5f, flat);
    over.z = up.end.z;
    const Q3AasHit across = body_line(up.end, over, kQ3AasPresenceStand, ms.entity);
    if (across.start_solid) return false;
    const sh::Vec3f down{across.end.x, across.end.y, ms.origin.z};
    const Q3AasHit land = body_line(across.end, down, kQ3AasPresenceStand, ms.entity);
    if (land.start_solid || land.fraction >= 1) return false;
    if (land.end.z - ms.origin.z < lib.step) return false;
    act(q3act::kJump);
    move(flat, speed);
    ms.flags |= q3mfl::kBarrierJump;
    return true;
  }

  // An entity three units ahead, or one stood on outside any area with ways.
  void check_blocked(sh::Vec3f dir, bool check_floor, Q3BotMoveResult& r) const {
    sh::Vec3f mins, maxs;
    q3_aas_presence_box(ms.presence, mins, maxs);
    if (std::fabs(sh::dot(dir, kUp)) < 0.7f) {
      mins.z += lib.step;  // the bot can step onto what is lower
      maxs.z -= 10;        // and duck a little under a low ceiling
    }
    const Q3AasWorldHit ahead = trace(ms.origin, mins, maxs, sh::mad(ms.origin, 3, dir), ms.entity,
                                      kSolidMask | gc::kQ3Body);
    if (!ahead.start_solid && ahead.entity != kQ3AasWorldEntity && ahead.entity != kQ3AasNoEntity) {
      r.blocked = true;
      r.blocker = ahead.entity;
      return;
    }
    if (!check_floor || has_ways(ms.area)) return;
    q3_aas_presence_box(ms.presence, mins, maxs);
    const Q3AasWorldHit under =
        trace(ms.origin, mins, maxs, sh::mad(ms.origin, -3, kUp), ms.entity, kSolidMask);
    if (!under.start_solid && under.entity != kQ3AasWorldEntity && under.entity != kQ3AasNoEntity) {
      r.blocked = true;
      r.blocker = under.entity;
      r.flags |= q3mr::kOnObstacle;
    }
  }

  // The entity the bot stands on (not the world), or -1.
  int32_t stood_on() const {
    sh::Vec3f mins, maxs;
    q3_aas_presence_box(ms.presence, mins, maxs);
    const Q3AasWorldHit hit =
        trace(ms.origin, mins, maxs, sh::mad(ms.origin, -3, kUp), ms.entity, kSolidMask);
    if (!hit.start_solid && hit.entity != kQ3AasWorldEntity && hit.entity != kQ3AasNoEntity)
      return hit.entity;
    return -1;
  }

  // Steering in the air towards `goal` while falling: false when it never comes down to it in
  // half a second.
  bool air_control(sh::Vec3f goal, sh::Vec3f& dir, float& speed) const {
    sh::Vec3f at = ms.origin, step = ms.velocity * 0.1f;
    for (int i = 0; i < 50; ++i) {
      step.z =
          static_cast<float>(static_cast<double>(step.z) - static_cast<double>(lib.gravity) * 0.01);
      if (step.z < 0 && at.z + step.z < goal.z) {
        step = step * ((goal.z - at.z) / step.z);
        at = at + step;
        dir = goal - at;
        float d = sh::normalize(dir);
        if (d > 32) d = 32;
        speed = 400 - (400 - 13 * d);
        return true;
      }
      at = at + step;
    }
    dir = {};
    speed = 400;
    return false;
  }

  // --- choosing the way -------------------------------------------------------------------

  bool travel_allowed(const Q3AasWay& w, int32_t allowed) const {
    int32_t need = q3_tfl_of(static_cast<Q3Travel>(kind_of(w)));
    if (w.kind & kQ3TravelNotRed) need |= q3tfl::kNotRed;
    if (w.kind & kQ3TravelNotBlue) need |= q3tfl::kNotBlue;
    if (need & ~allowed) return false;
    const size_t a = static_cast<size_t>(w.area);
    const int32_t entering = a < lib.routes.area_tfl.size() ? lib.routes.area_tfl[a] : 0;
    return (entering & ~allowed) == 0;
  }

  // Which avoid spot (if any) the way leads through: kQ3AvoidAlways wins at once.
  int32_t avoided_by(sh::Vec3f origin, const Q3AasWay& w,
                     const std::vector<Q3BotAvoidSpot>& spots) const {
    const bool between = checks_between(kind_of(w));
    int32_t found = kQ3AvoidClear;
    for (const Q3BotAvoidSpot& s : spots) {
      const float r2 = s.radius * s.radius;
      float d2 = segment_distance_sq(s.at, origin, w.start);
      if (d2 < r2 && length_sq(origin - s.at) > d2) {
        found = s.kind;
      } else if (between) {
        d2 = segment_distance_sq(s.at, w.start, w.end);
        if (d2 < r2 && length_sq(w.start - s.at) > d2) found = s.kind;
      } else if (d2 < r2 && length_sq(w.start - s.at) > d2) {
        found = s.kind;
      }
      if (found == kQ3AvoidAlways) return found;
    }
    return found;
  }

  struct Avoid {
    int32_t way = 0, tries = 0;
    float until = 0;
  };

  // The way out of `area` quickest to the goal, or 0.
  int32_t way_to_goal(sh::Vec3f origin, int32_t area, int32_t last_goal_area, int32_t last_area,
                      const Avoid& avoid, const Q3BotGoal& goal, int32_t allowed,
                      int32_t move_allowed, const std::vector<Q3BotAvoidSpot>* spots,
                      int32_t* flags) {
    if (area == 0) return 0;
    if ((settings(area).contents & kQ3AasDoNotEnter) ||
        (settings(goal.area).contents & kQ3AasDoNotEnter)) {
      allowed |= q3tfl::kDoNotEnter;
      move_allowed |= q3tfl::kDoNotEnter;
    }
    const Q3AasAreaSettings& s = settings(area);
    int32_t best = 0, best_time = 0;
    for (int32_t n = s.first_way; n < s.first_way + s.way_count; ++n) {
      if (avoid.way == n && avoid.until >= lib.time && avoid.tries > kAvoidTries) continue;
      const Q3AasWay& w = way(n);
      // Never straight back while the goal is the same.
      if (last_goal_area == goal.area && w.area == last_area) continue;
      if (!travel_allowed(w, move_allowed)) continue;
      int32_t time = 0, first = 0;
      if (!q3_aas_route(lib.routes, w.area, &w.end, goal.area, allowed, time, first) || time == 0)
        continue;
      if (spots && avoided_by(origin, w, *spots) != kQ3AvoidClear) {
        if (flags) *flags |= q3mr::kBlockedBySpot;
        continue;
      }
      time += w.time;
      if (best_time == 0 || time < best_time) {
        best_time = time;
        best = n;
      }
    }
    return best;
  }

  Avoid avoid_of() const { return {ms.avoid_way, ms.avoid_tries, ms.avoid_until}; }

  void avoid_later(int32_t n) {
    if (ms.avoid_way == n) {
      ms.avoid_tries = ms.avoid_until > lib.time ? ms.avoid_tries + 1 : 1;
      ms.avoid_until = lib.time + kAvoidFor;
    } else if (ms.avoid_until < lib.time) {
      ms.avoid_way = n;
      ms.avoid_until = lib.time + kAvoidFor;
      ms.avoid_tries = 1;
    }
  }

  // --- the kinds of way -------------------------------------------------------------------

  using R = Q3BotMoveResult;

  R walk(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = flat_to(w.start, ms.origin);
    float d = sh::normalize(dir);
    check_blocked(dir, true, r);
    if (d < 10) {
      dir = flat_to(w.end, ms.origin);
      d = sh::normalize(dir);
    }
    if (!(settings(w.area).presence & kQ3AasPresenceStand) && d < 20) act(q3act::kCrouch);
    const float gap = gap_distance(ms.origin, dir, ms.entity);
    float speed;
    if (ms.flags & q3mfl::kWalk) {
      speed = gap > 0 ? 200 - (180 - 1 * gap) : 200;
      act(q3act::kWalk);
    } else {
      speed = gap > 0 ? 400 - (360 - 2 * gap) : 400;
    }
    move(dir, speed);
    r.dir = dir;
    return r;
  }

  R crouch(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = flat_to(w.end, ms.origin);
    sh::normalize(dir);
    check_blocked(dir, true, r);
    act(q3act::kCrouch);
    move(dir, 400);
    r.dir = dir;
    return r;
  }

  R barrier(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = flat_to(w.start, ms.origin);
    float d = sh::normalize(dir);
    check_blocked(dir, true, r);
    if (d < 9) {
      act(q3act::kJump);
    } else {
      if (d > 60) d = 60;
      move(dir, 360 - (360 - 6 * d));
    }
    r.dir = dir;
    return r;
  }

  R barrier_air(const Q3AasWay& w) {
    R r;
    if (ms.velocity.z < 250) {
      sh::Vec3f dir = flat_to(w.end, ms.origin);
      sh::normalize(dir);
      check_blocked(dir, true, r);
      move(dir, 400);
      r.dir = dir;
    }
    return r;
  }

  R swim(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = w.start - ms.origin;
    sh::normalize(dir);
    check_blocked(dir, true, r);
    move(dir, 400);
    r.dir = dir;
    r.view = gc::q3_to_angles(dir);
    r.flags |= q3mr::kSwimView;
    return r;
  }

  R water_jump(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = w.end - ms.origin;
    sh::Vec3f flat{dir.x, dir.y, 0};
    dir.z += 15 + crandom() * 40;
    sh::normalize(dir);
    const float d = sh::normalize(flat);
    act(q3act::kForward);
    if (d < 40) act(q3act::kUp);
    r.view = gc::q3_to_angles(dir);
    r.flags |= q3mr::kMovementView;
    r.dir = dir;
    return r;
  }

  R water_jump_air(const Q3AasWay& w) {
    R r;
    if (ms.flags & q3mfl::kWaterJump) return r;
    // Not in a liquid any more (32 below): nothing to do.
    if (!(contents({ms.origin.x, ms.origin.y, ms.origin.z - 32}) & kLiquids)) return r;
    sh::Vec3f dir = w.end - ms.origin;
    dir.x += crandom() * 10;
    dir.y += crandom() * 10;
    dir.z += 70 + crandom() * 10;
    sh::normalize(dir);
    move(dir, 400);
    r.view = gc::q3_to_angles(dir);
    r.flags |= q3mr::kMovementView;
    r.dir = dir;
    return r;
  }

  R off_ledge(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = w.start - ms.origin;
    sh::normalize(dir);
    check_blocked(dir, true, r);
    const float reach = sh::length(flat_to(w.end, w.start));
    sh::Vec3f flat = flat_to(w.start, ms.origin);
    float d = sh::normalize(flat);
    float speed;
    if (d < 48) {
      flat = flat_to(w.end, ms.origin);
      sh::normalize(flat);
      if (reach < 20)
        speed = 100;
      else if (!q3_aas_jump_run_speed(lib.physics, 0, w.start, w.end, speed))
        speed = 400;
    } else if (reach < 20) {
      if (d > 64) d = 64;
      speed = 400 - (256 - 4 * d);
    } else {
      speed = 400;
    }
    check_blocked(flat, true, r);
    move(flat, speed);
    r.dir = flat;
    return r;
  }

  R off_ledge_air(const Q3AasWay& w) {
    R r;
    const sh::Vec3f dir = w.end - ms.origin;
    check_blocked(dir, true, r);
    sh::Vec3f back = flat_to(w.end, ms.origin);
    const float d = sh::normalize(back);
    const sh::Vec3f aim = d > 16 ? sh::mad(w.end, 16, back) : w.end;
    sh::Vec3f steer;
    float speed;
    if (!air_control(aim, steer, speed)) {
      steer = {dir.x, dir.y, 0};
      sh::normalize(steer);
      speed = 400;
    }
    move(steer, speed);
    r.dir = steer;
    return r;
  }

  R jump(const Q3AasWay& w) {
    R r;
    const sh::Vec3f run = q3_aas_jump_run_start(aas, lib.world, lib.physics, w);
    sh::Vec3f dir = flat_to(run, w.start);
    sh::normalize(dir);
    const sh::Vec3f start{w.start.x, w.start.y, w.start.z + 1};
    sh::Vec3f run_from = sh::mad(w.start, 80, dir);
    // The run-up stops short of where the floor leaves the way's area.
    float back = 0;
    for (; back < 80; back += 10) {
      sh::Vec3f probe = sh::mad(start, back + 10, dir);
      probe.z += 1;
      if (q3_aas_area_at(aas, probe) != ms.way_area) break;
    }
    if (back < 80) run_from = sh::mad(w.start, back, dir);
    sh::Vec3f to_start = flat_to(ms.origin, w.start);
    const float d1 = sh::normalize(to_start);
    sh::Vec3f to_run = flat_to(ms.origin, run_from);
    float d2 = sh::normalize(to_run);
    if (sh::dot(to_start, to_run) < -0.8f || d2 < 5) {
      dir = flat_to(w.end, ms.origin);
      sh::normalize(dir);
      if (d1 < 24)
        act(q3act::kJump);
      else if (d1 < 32)
        act(q3act::kDelayedJump);
      move(dir, 600);
      ms.jumped_way = ms.last_way;
    } else {
      dir = flat_to(run_from, ms.origin);
      sh::normalize(dir);
      if (d2 > 80) d2 = 80;
      move(dir, 400 - (400 - 5 * d2));
    }
    r.dir = dir;
    return r;
  }

  R jump_air(const Q3AasWay& w) {
    R r;
    if (!ms.jumped_way) return r;
    sh::Vec3f dir = flat_to(w.end, ms.origin);
    const float d = sh::normalize(dir);
    sh::Vec3f across = flat_to(w.end, w.start);
    sh::normalize(across);
    if (sh::dot(dir, across) < -0.5f && d < 24) return r;  // past the end already
    move(dir, 800);
    r.dir = dir;
    return r;
  }

  R ladder(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = w.end - ms.origin;
    sh::normalize(dir);
    r.view = gc::q3_to_angles({dir.x, dir.y, 3 * dir.z});  // face the ladder, up or down
    move({}, 0);
    act(q3act::kForward);
    r.flags |= q3mr::kMovementView;
    r.dir = dir;
    return r;
  }

  R teleport(const Q3AasWay& w) {
    R r;
    if (ms.flags & q3mfl::kTeleported) return r;
    sh::Vec3f dir = w.start - ms.origin;
    if (!(ms.flags & q3mfl::kSwimming)) dir.z = 0;
    const float d = sh::normalize(dir);
    check_blocked(dir, true, r);
    move(dir, d < 30 ? 200 : 400);
    if (ms.flags & q3mfl::kSwimming) r.flags |= q3mr::kSwimView;
    r.dir = dir;
    return r;
  }

  // Towards a point (horizontally unless swimming), slowing within 60 units, with a barrier
  // jump on the way unless swimming.
  void approach(sh::Vec3f dir, float d, float top, float least, R& r) {
    if (d > 60) d = 60;
    const float speed = top - (top - 6 * d);
    if (!(ms.flags & q3mfl::kSwimming) && !barrier_jump(dir, 50)) {
      if (speed > least) move(dir, speed);
    }
    r.dir = dir;
    if (ms.flags & q3mfl::kSwimming) r.flags |= q3mr::kSwimView;
  }

  // Riding a mover: to its end when near it, else to its centre.
  void ride(const Q3AasWay& w, bool at_end, R& r) {
    if (at_end) {
      sh::Vec3f dir = flat_to(w.end, ms.origin);
      sh::normalize(dir);
      if (!barrier_jump(dir, 100)) move(dir, 400);
      r.dir = dir;
      return;
    }
    sh::Vec3f dir = flat_to(mover_bottom(w), ms.origin);
    float d = sh::normalize(dir);
    if (d > 10) {
      if (d > 100) d = 100;
      move(dir, 400 - (400 - 4 * d));
      r.dir = dir;
    }
  }

  // Near the way's end off the mover: step off and stop using the way.
  bool near_end(const Q3AasWay& w, R& r) {
    const sh::Vec3f dir = w.end - ms.origin;
    float d = sh::length(dir);
    if (d >= 64) return false;
    if (d > 60) d = 60;
    const float speed = 360 - (360 - 6 * d);
    if ((ms.flags & q3mfl::kSwimming) || !barrier_jump(dir, 50)) {
      if (speed > 5) move(dir, speed);
    }
    r.dir = dir;
    if (ms.flags & q3mfl::kSwimming) r.flags |= q3mr::kSwimView;
    ms.way_until = 0;
    return true;
  }

  // Waiting at the way's start for the mover to come.
  void wait_for(sh::Vec3f to_start, float d, int32_t why, R& r) {
    check_blocked(to_start, false, r);
    approach(to_start, d, 360, 5, r);
    r.why = why;
    r.flags |= q3mr::kWaiting;
  }

  // Onto the mover: to its centre when close to the start, nearer the centre, or past it.
  void board(const Q3AasWay& w, sh::Vec3f to_start, float d1, R& r) {
    sh::Vec3f to_mid = mover_bottom(w) - ms.origin;
    if (!(ms.flags & q3mfl::kSwimming)) to_mid.z = 0;
    const float d2 = sh::normalize(to_mid);
    const bool mid = d1 < 20 || d2 < d1 || sh::dot(to_start, to_mid) < 0;
    const sh::Vec3f dir = mid ? to_mid : to_start;
    check_blocked(dir, false, r);
    float d = mid ? d2 : d1;
    if (d > 60) d = 60;
    const float speed = 400 - (400 - 6 * d);
    if (!(ms.flags & q3mfl::kSwimming) && !barrier_jump(dir, 50)) move(dir, speed);
    r.dir = dir;
    if (ms.flags & q3mfl::kSwimming) r.flags |= q3mr::kSwimView;
  }

  sh::Vec3f towards_start(const Q3AasWay& w, float& d) const {
    sh::Vec3f dir = w.start - ms.origin;
    if (!(ms.flags & q3mfl::kSwimming)) dir.z = 0;
    d = sh::normalize(dir);
    return dir;
  }

  R elevator(const Q3AasWay& w) {
    R r;
    if (on_mover(w)) {
      // The distance cut to whole units, as shipped.
      const int up = static_cast<int>(ms.origin.z - w.end.z);
      ride(w, static_cast<float>(std::abs(up)) < lib.barrier, r);
      return r;
    }
    if (near_end(w, r)) return r;
    float d1 = 0;
    const sh::Vec3f to_start = towards_start(w, d1);
    if (!mover_down(w)) {
      wait_for(to_start, d1, q3mr::kElevatorUp, r);
      return r;
    }
    board(w, to_start, d1, r);
    return r;
  }

  R elevator_air(const Q3AasWay& w) {
    R r;
    sh::Vec3f bottom = mover_bottom(w) - ms.origin, top = w.end - ms.origin;
    sh::Vec3f& dir = std::fabs(bottom.z) < std::fabs(top.z) ? bottom : top;
    sh::normalize(dir);
    move(dir, 300);
    return r;
  }

  R bob(const Q3AasWay& w) {
    R r;
    sh::Vec3f start, end, now;
    bob_ends(w, start, end, now);
    if (on_mover(w)) {
      ride(w, sh::length(now - end) < 24, r);
      return r;
    }
    if (near_end(w, r)) return r;
    float d1 = 0;
    const sh::Vec3f to_start = towards_start(w, d1);
    if (sh::length(now - start) > 16) {
      wait_for(to_start, d1, q3mr::kWaitForBob, r);
      return r;
    }
    board(w, to_start, d1, r);
    return r;
  }

  R bob_air(const Q3AasWay& w) {
    R r;
    sh::Vec3f start, end, now;
    bob_ends(w, start, end, now);
    const sh::Vec3f off_end = now - end;
    if (sh::length(off_end) < 16) {
      sh::Vec3f dir = w.end - ms.origin;
      if (!(ms.flags & q3mfl::kSwimming)) dir.z = 0;
      float d = sh::normalize(dir);
      if (d > 60) d = 60;
      const float speed = 360 - (360 - 6 * d);
      // As shipped: the move goes along the platform's offset, not towards the way's end.
      if (speed > 5) move(off_end, speed);
      r.dir = off_end;
      if (ms.flags & q3mfl::kSwimming) r.flags |= q3mr::kSwimView;
      return r;
    }
    sh::Vec3f dir = mover_bottom(w) - ms.origin;
    if (!(ms.flags & q3mfl::kSwimming)) dir.z = 0;
    float d = sh::normalize(dir);
    if (d > 5) {
      if (d > 100) d = 100;
      move(dir, 400 - (400 - 4 * d));
      r.dir = dir;
    }
    return r;
  }

  R weapon_jump(const Q3AasWay& w, int32_t weapon, bool aims_first) {
    R r;
    sh::Vec3f dir = flat_to(w.start, ms.origin);
    float d = sh::normalize(dir);
    // The rocket jump looks down its way before it checks the aim; the BFG jump checks the aim
    // it has not set yet (straight ahead), as shipped.
    if (aims_first) {
      r.view = gc::q3_to_angles(dir);
      r.view.x = 90;
    }
    if (d < 5 && std::fabs(turn_between(r.view.x, ms.view.x)) < 5 &&
        std::fabs(turn_between(r.view.y, ms.view.y)) < 5) {
      dir = flat_to(w.end, ms.origin);
      sh::normalize(dir);
      act(q3act::kJump);
      act(q3act::kAttack);
      move(dir, 800);
      ms.jumped_way = ms.last_way;
    } else {
      if (d > 80) d = 80;
      move(dir, 400 - (400 - 5 * d));
    }
    r.view = gc::q3_to_angles(dir);
    r.view.x = 90;  // straight down
    hands.view = r.view;
    r.flags |= q3mr::kMovementViewSet;
    hands.weapon = weapon;
    r.weapon = weapon;
    r.flags |= q3mr::kMovementWeapon;
    r.dir = dir;
    return r;
  }

  R weapon_jump_air(const Q3AasWay& w) {
    R r;
    if (!ms.jumped_way) return r;
    sh::Vec3f dir;
    float speed;
    if (!air_control(w.end, dir, speed)) {
      dir = flat_to(w.end, ms.origin);
      sh::normalize(dir);
      speed = 400;
    }
    move(dir, speed);
    r.dir = dir;
    return r;
  }

  R jump_pad(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir = flat_to(w.start, ms.origin);
    sh::normalize(dir);
    check_blocked(dir, true, r);
    move(dir, 400);
    r.dir = dir;
    return r;
  }

  R jump_pad_air(const Q3AasWay& w) {
    R r;
    sh::Vec3f dir;
    float speed;
    if (!air_control(w.end, dir, speed)) {
      dir = flat_to(w.end, ms.origin);
      sh::normalize(dir);
      speed = 400;
    }
    check_blocked(dir, true, r);
    move(dir, speed);
    r.dir = dir;
    return r;
  }

  // The way's hands on the ground (`air` false) or finishing it in the air.
  R travel(const Q3AasWay& w, bool air) {
    switch (static_cast<Q3Travel>(kind_of(w))) {
      case Q3Travel::walk:
        return walk(w);
      case Q3Travel::crouch:
        return air ? R{} : crouch(w);
      case Q3Travel::barrier_jump:
        return air ? barrier_air(w) : barrier(w);
      case Q3Travel::ladder:
        return ladder(w);
      case Q3Travel::walk_off_ledge:
        return air ? off_ledge_air(w) : off_ledge(w);
      case Q3Travel::jump:
        return air ? jump_air(w) : jump(w);
      case Q3Travel::swim:
        return swim(w);
      case Q3Travel::water_jump:
        return air ? water_jump_air(w) : water_jump(w);
      case Q3Travel::teleport:
        return air ? R{} : teleport(w);
      case Q3Travel::elevator:
        return air ? elevator_air(w) : elevator(w);
      case Q3Travel::rocket_jump:
        return air ? weapon_jump_air(w) : weapon_jump(w, lib.rocket_weapon, true);
      case Q3Travel::bfg_jump:
        return air ? weapon_jump_air(w) : weapon_jump(w, lib.bfg_weapon, false);
      case Q3Travel::jump_pad:
        return air ? jump_pad_air(w) : jump_pad(w);
      case Q3Travel::func_bob:
        return air ? bob_air(w) : bob(w);
      default:
        return R{};
    }
  }

  R in_goal_area(const Q3BotGoal& goal) {
    R r;
    sh::Vec3f dir = flat_to(goal.origin, ms.origin);
    if (ms.flags & q3mfl::kSwimming) {
      dir.z = goal.origin.z - ms.origin.z;
      r.travel = static_cast<int32_t>(Q3Travel::swim);
    } else {
      r.travel = static_cast<int32_t>(Q3Travel::walk);
    }
    float d = sh::normalize(dir);
    if (d > 100) d = 100;
    float speed = 400 - (400 - 4 * d);
    if (speed < 10) speed = 0;
    check_blocked(dir, true, r);
    move(dir, speed);
    r.dir = dir;
    if (ms.flags & q3mfl::kSwimming) {
      r.view = gc::q3_to_angles(dir);
      r.flags |= q3mr::kSwimView;
    }
    ms.last_way = 0;
    ms.last_area = 0;
    ms.last_goal_area = goal.area;
    ms.last_origin = ms.origin;
    return r;
  }

  // Standing on an entity: a plat or a bobbing platform takes its own way; a door or a static
  // model is fine inside an area with ways; anything else blocks. True when the move ends here.
  bool on_entity(R& r) {
    const int32_t e = stood_on();
    if (e == -1) return false;
    const int32_t n = entity_model(e);
    const Q3BotModelKind k = model(n).kind;
    auto block = [&] {
      r.blocked = true;
      r.blocker = e;
      r.flags |= q3mr::kOnObstacle;
      return true;
    };
    if (k == Q3BotModelKind::plat || k == Q3BotModelKind::bob) {
      const Q3Travel own = k == Q3BotModelKind::plat ? Q3Travel::elevator : Q3Travel::func_bob;
      const Q3AasWay& now = way(ms.last_way);
      if (!is(now, own) || model_of(now) != n) {
        const int32_t found = mover_way(n);
        if (found == 0) return block();
        ms.last_way = found;
        ms.way_until = lib.time + keep_for(kind_of(way(found)));
      }
      r.flags |= k == Q3BotModelKind::plat ? q3mr::kOnElevator : q3mr::kOnBob;
      return false;
    }
    if (k == Q3BotModelKind::still || k == Q3BotModelKind::door) {
      ms.area = q3_bot_way_area(lib, ms.origin);
      return has_ways(ms.area) ? false : block();
    }
    return block();
  }

  // The first elevator way of inline model `n`, or bobbing way of it.
  int32_t mover_way(int32_t n) const {
    for (size_t i = 1; i < aas.ways.size(); ++i) {
      const Q3AasWay& w = aas.ways[i];
      if (is(w, Q3Travel::elevator) && w.face == n) return static_cast<int32_t>(i);
      if (is(w, Q3Travel::func_bob) && model_of(w) == n) return static_cast<int32_t>(i);
    }
    return 0;
  }

  // Whether the way from the last frame still holds.
  bool keeps_way(const Q3AasWay& w, const Q3BotGoal& goal, int32_t allowed, const R& r) {
    int32_t need = q3_tfl_of(static_cast<Q3Travel>(kind_of(w)));
    if (w.kind & kQ3TravelNotRed) need |= q3tfl::kNotRed;
    if (w.kind & kQ3TravelNotBlue) need |= q3tfl::kNotBlue;
    if (!(need & allowed)) return false;
    if (is(w, Q3Travel::grapple))
      return ms.way_until >= lib.time && !(ms.flags & q3mfl::kGrappleReset);
    if (is(w, Q3Travel::elevator) || is(w, Q3Travel::func_bob)) {
      // As shipped, only a bobbing platform underfoot holds the way longer.
      if (r.flags & q3mr::kOnBob) ms.way_until = lib.time + 5;
      return ms.area != w.area && ms.way_until >= lib.time;
    }
    return ms.last_goal_area == goal.area && ms.way_until >= lib.time && ms.last_area == ms.area;
  }

  void on_ground_or_swimming(const Q3BotGoal& goal, int32_t allowed, R& r) {
    ms.area = q3_bot_way_area(lib, ms.origin);
    if (ms.area == 0) {
      r.failure = r.blocked = true;
      r.blocker = 0;
      r.why = q3mr::kInSolid;
      return;
    }
    if (ms.area == goal.area) {
      r = in_goal_area(goal);
      return;
    }
    int32_t n = ms.last_way;
    if (n && !keeps_way(way(n), goal, allowed, r)) n = 0;
    int32_t spot_flags = 0;
    if (!n) {
      n = way_to_goal(ms.origin, ms.area, ms.last_goal_area, ms.last_area, avoid_of(), goal,
                      allowed, allowed, &ms.spots, &spot_flags);
      ms.way_area = ms.area;
      ms.jumped_way = 0;
      ms.flags &= ~q3mfl::kGrappleReset;
      if (n) {
        ms.way_until = lib.time + keep_for(kind_of(way(n)));
        avoid_later(n);
      }
    }
    ms.last_way = n;
    ms.last_goal_area = goal.area;
    ms.last_area = ms.area;
    if (!n) {
      r.failure = true;
      r.flags |= spot_flags;
      return;
    }
    const Q3AasWay& w = way(n);
    const int32_t kept = r.flags;
    r = travel(w, false);
    r.flags |= kept & (q3mr::kOnElevator | q3mr::kOnBob);
    r.travel = w.kind;
    r.flags |= spot_flags;
  }

  // In the air: find the way being finished, a jump pad used unknowingly included.
  void in_air(const Q3BotGoal& goal, int32_t allowed, R& r) {
    const sh::Vec3f back = sh::mad(ms.origin, -2 * ms.think_time, ms.velocity);
    const std::vector<Q3AasCrossing> crossed = q3_aas_trace_areas(aas, ms.origin, back, 16);
    for (auto c = crossed.rbegin(); c != crossed.rend(); ++c) {
      if (!(settings(c->area).contents & kQ3AasJumpPad)) continue;
      int32_t n = way_to_goal(back, c->area, ms.last_goal_area, ms.last_area, avoid_of(), goal,
                              allowed, q3tfl::kJumpPad, &ms.spots, nullptr);
      // Avoid spots are not asked for a jump pad's route: an empty list asks none.
      if (!n) {
        const Q3AasAreaSettings& s = settings(c->area);
        for (int32_t i = s.first_way; i < s.first_way + s.way_count && !n; ++i)
          if (is(way(i), Q3Travel::jump_pad)) n = i;
      }
      if (n) {
        ms.last_way = n;
        ms.last_area = c->area;
        break;
      }
    }
    if (!ms.last_way) return;
    const Q3AasWay& w = way(ms.last_way);
    const int32_t kept = r.flags;
    r = travel(w, true);
    r.flags |= kept & (q3mr::kOnElevator | q3mr::kOnBob);
    r.travel = w.kind;
  }
};

}  // namespace

Q3BotLib q3_bot_lib(const Q3Aas& aas, const Q3BotSettings& settings) {
  Q3BotLib lib;
  lib.aas = &aas;
  lib.routes = q3_aas_routes(aas);
  lib.links.in_area.resize(aas.areas.size());
  lib.physics = q3_aas_physics_from(settings);
  const auto n = [&](std::string_view name) { return q3_bot_setting_number(settings, name); };
  lib.step = n("sv_step");
  lib.barrier = n("sv_maxbarrier");
  lib.gravity = n("sv_gravity");
  lib.rocket_weapon = static_cast<int32_t>(n("weapindex_rocketlauncher"));
  lib.bfg_weapon = static_cast<int32_t>(n("weapindex_bfg10k"));
  const int32_t clients = static_cast<int32_t>(n("maxclients"));
  lib.hands.resize(static_cast<size_t>(clients > 0 ? clients : 0));
  return lib;
}

void q3_bot_move_begin(Q3BotMoveState& ms, const Q3BotMoveInit& init) {
  ms.origin = init.origin;
  ms.velocity = init.velocity;
  ms.view_offset = init.view_offset;
  ms.entity = init.entity;
  ms.client = init.client;
  ms.think_time = init.think_time;
  ms.presence = init.presence;
  ms.view = init.view;
  constexpr int32_t kFromGame = q3mfl::kOnGround | q3mfl::kTeleported | q3mfl::kWaterJump |
                                q3mfl::kWalk | q3mfl::kGrapplePull;
  ms.flags = (ms.flags & ~kFromGame) | (init.flags & kFromGame);
}

Q3BotMoveResult q3_bot_move_to_goal(Q3BotLib& lib, Q3BotMoveState& ms, const Q3BotGoal* goal,
                                    int32_t allowed) {
  Q3BotMoveResult r;
  if (!lib.aas || ms.client < 0 || static_cast<size_t>(ms.client) >= lib.hands.size()) {
    r.failure = true;
    return r;
  }
  Mover m(lib, ms);
  // The grapple is never in use (see the header): only its flag is let go.
  if (!is(m.way(ms.last_way), Q3Travel::grapple)) ms.flags &= ~q3mfl::kActiveGrapple;
  if (!goal) {
    r.failure = true;
    return r;
  }
  ms.flags &= ~(q3mfl::kSwimming | q3mfl::kAgainstLadder);
  if (q3_aas_on_ground(*lib.aas, &lib.links, lib.physics, ms.origin, ms.presence, ms.entity))
    ms.flags |= q3mfl::kOnGround;
  if ((ms.flags & q3mfl::kOnGround) && m.on_entity(r)) return r;
  if (q3_aas_swimming(lib.world, ms.origin)) ms.flags |= q3mfl::kSwimming;
  if (q3_aas_against_ladder(*lib.aas, ms.origin)) ms.flags |= q3mfl::kAgainstLadder;
  if (ms.flags & (q3mfl::kOnGround | q3mfl::kSwimming | q3mfl::kAgainstLadder))
    m.on_ground_or_swimming(*goal, allowed, r);
  else
    m.in_air(*goal, allowed, r);
  if (r.blocked) ms.way_until -= 10 * ms.think_time;
  ms.last_origin = ms.origin;
  return r;
}

bool q3_bot_move_in_direction(Q3BotLib& lib, Q3BotMoveState& ms, sh::Vec3f dir, float speed,
                              int32_t kind) {
  if (!lib.aas || ms.client < 0 || static_cast<size_t>(ms.client) >= lib.hands.size()) return false;
  Mover m(lib, ms);
  if (q3_aas_swimming(lib.world, ms.origin)) {
    sh::Vec3f unit = dir;
    sh::normalize(unit);
    m.move(unit, speed);
    return true;
  }
  if (q3_aas_on_ground(*lib.aas, &lib.links, lib.physics, ms.origin, ms.presence, ms.entity))
    ms.flags |= q3mfl::kOnGround;
  if (!(ms.flags & q3mfl::kOnGround)) {
    // In the air after a barrier jump: steer once near the top or coming down.
    if ((ms.flags & q3mfl::kBarrierJump) && ms.velocity.z < 50) m.move(dir, speed);
    return true;
  }
  if (m.barrier_jump(dir, speed)) return true;
  ms.flags &= ~q3mfl::kBarrierJump;
  const int32_t presence =
      (kind & q3mv::kCrouch) && !(kind & q3mv::kJump) ? kQ3AasPresenceCrouch : kQ3AasPresenceStand;
  sh::Vec3f flat{dir.x, dir.y, 0};
  sh::normalize(flat);
  if (!(kind & q3mv::kJump) && m.gap_distance(ms.origin, flat, ms.entity) > 0) kind |= q3mv::kJump;
  Q3AasMoveAsk ask;
  ask.entity = ms.entity;
  ask.origin = ms.origin;
  ask.origin.z += 0.5f;
  ask.presence = presence;
  ask.velocity = ms.velocity;
  ask.wish = flat * speed;
  if (kind & q3mv::kJump) {
    ask.wish.z = 400;
    ask.frames = 30;
    ask.wish_frames = 1;
    ask.stop = q3se::kHitGround | q3se::kHardLanding | q3se::kEnterWater | q3se::kEnterSlime |
               q3se::kEnterLava;
  } else {
    ask.frames = ask.wish_frames = 2;
    ask.stop = q3se::kHardLanding | q3se::kEnterWater | q3se::kEnterSlime | q3se::kEnterLava;
  }
  Q3AasMove move;
  q3_aas_predict(*lib.aas, &lib.links, lib.world, lib.physics, ask, move);
  if (move.frames >= ask.frames && (kind & q3mv::kJump)) return false;
  if (move.stopped_by & (q3se::kEnterSlime | q3se::kEnterLava | q3se::kHardLanding)) return false;
  if (move.stopped_by & q3se::kHitGround) {
    sh::Vec3f along = move.velocity;
    sh::normalize(along);
    if (m.gap_distance(move.end, along, ms.entity) > 0) return false;
    if (m.gap_distance(move.end, flat, ms.entity) > 0) return false;
  }
  if (sh::length(flat_to(move.end, ms.origin)) < speed * ms.think_time * 0.5f) return false;
  if (kind & q3mv::kJump) m.act(q3act::kJump);
  if (kind & q3mv::kCrouch) m.act(q3act::kCrouch);
  m.move(flat, speed);
  return true;
}

int32_t q3_bot_way_area_at_floor(const Q3BotLib& lib, sh::Vec3f origin, bool at_floor) {
  const Q3Aas& aas = *lib.aas;
  auto has_ways = [&](int32_t a) {
    return a > 0 && static_cast<size_t>(a) < aas.settings.size() &&
           aas.settings[static_cast<size_t>(a)].way_count > 0;
  };
  int32_t first = 0;
  for (int pass = 0; pass < 2; ++pass) {
    sh::Vec3f at = origin;
    if (pass > 0) {
      const Q3AasHit down = q3_aas_trace(aas, origin, {origin.x, origin.y, origin.z - 800},
                                         kQ3AasPresenceCrouch, nullptr, -1);
      if (!down.start_solid) at = down.end;
    }
    first = 0;
    const int32_t here = q3_aas_area_at(aas, at);
    if (here) {
      first = here;
      if (has_ways(here)) return here;
    }
    int32_t best = 0;
    float best_d = 999999;
    for (int z = 1; z >= -1; --z) {
      for (int x = 1; x >= -1; --x) {
        for (int y = 1; y >= -1; --y) {
          const sh::Vec3f probe{at.x + static_cast<float>(x * 8), at.y + static_cast<float>(y * 8),
                                at.z + static_cast<float>(z * 12)};
          for (const Q3AasCrossing& c : q3_aas_trace_areas(aas, at, probe, 10)) {
            if (!has_ways(c.area)) continue;
            const float d = sh::length(c.at - at);
            if (d < best_d) {
              best = c.area;
              best_d = d;
            }
          }
        }
      }
      if (best) return best;
    }
    if (!at_floor) break;
  }
  return first;
}

int32_t q3_bot_way_area(const Q3BotLib& lib, sh::Vec3f origin) {
  const Q3Aas& aas = *lib.aas;
  auto has_ways = [&](int32_t a) {
    return a > 0 && static_cast<size_t>(a) < aas.settings.size() &&
           aas.settings[static_cast<size_t>(a)].way_count > 0;
  };
  int32_t first = q3_aas_area_at(aas, origin);
  if (first && has_ways(first)) return first;
  for (const Q3AasCrossing& c :
       q3_aas_trace_areas(aas, origin, {origin.x, origin.y, origin.z + 4}, 10))
    if (has_ways(c.area)) return c.area;
  int32_t best = 0;
  float best_d = 999999;
  for (int z = 1; z >= -1; --z) {
    for (int x = 1; x >= -1; --x) {
      for (int y = 1; y >= -1; --y) {
        const sh::Vec3f probe{origin.x + static_cast<float>(x * 8),
                              origin.y + static_cast<float>(y * 8),
                              origin.z + static_cast<float>(z * 12)};
        for (const Q3AasCrossing& c : q3_aas_trace_areas(aas, origin, probe, 10)) {
          if (has_ways(c.area)) {
            const float d = sh::length(c.at - origin);
            if (d < best_d) {
              best = c.area;
              best_d = d;
            }
          }
          if (!first) first = c.area;
        }
      }
    }
    if (best) return best;
  }
  return first;
}

namespace {

// Adds the stretch `from`..`to` to a look-ahead of `most` units: true once it is used up.
bool add_stretch(sh::Vec3f from, sh::Vec3f to, float most, float& gone, sh::Vec3f& target) {
  sh::Vec3f dir = to - from;
  const float d = sh::normalize(dir);
  if (gone + d < most) {
    target = to;
    gone += d;
    return false;
  }
  target = sh::mad(from, most - gone, dir);
  gone = most;
  return true;
}

}  // namespace

bool q3_bot_view_target(Q3BotLib& lib, const Q3BotMoveState& ms, const Q3BotGoal* goal,
                        int32_t allowed, float ahead, sh::Vec3f& target) {
  if (!lib.aas || !ms.last_way || !goal || static_cast<size_t>(ms.client) >= lib.hands.size())
    return false;
  Q3BotMoveState copy = ms;
  Mover m(lib, copy);
  int32_t n = ms.last_way, last_area = ms.last_area;
  sh::Vec3f at = ms.origin;
  float gone = 0;
  while (n && gone < ahead) {
    const Q3AasWay& w = m.way(n);
    if (add_stretch(at, w.start, ahead, gone, target)) return true;
    if (is(w, Q3Travel::teleport) || is(w, Q3Travel::rocket_jump) || is(w, Q3Travel::bfg_jump))
      return true;  // never look past these
    if (!is(w, Q3Travel::jump_pad) && !is(w, Q3Travel::elevator) && !is(w, Q3Travel::func_bob)) {
      if (add_stretch(w.start, w.end, ahead, gone, target)) return true;
    }
    n = m.way_to_goal(w.end, w.area, ms.last_goal_area, last_area, m.avoid_of(), *goal, allowed,
                      allowed, nullptr, nullptr);
    at = w.end;
    last_area = w.area;
    if (last_area == goal->area) {
      add_stretch(w.end, goal->origin, ahead, gone, target);
      return true;
    }
  }
  return false;
}

bool q3_bot_predict_visible(Q3BotLib& lib, sh::Vec3f origin, int32_t area, const Q3BotGoal* goal,
                            int32_t allowed, sh::Vec3f& target) {
  if (!lib.aas || !goal || !area || !goal->area || lib.hands.empty()) return false;
  Q3BotMoveState scratch;
  Mover m(lib, scratch);
  auto seen = [&](sh::Vec3f p) {
    return m.trace(goal->origin, {}, {}, p, goal->entity, kSolidMask).fraction >= 1;
  };
  int32_t last_area = area;
  sh::Vec3f at = origin;
  for (int i = 0; i < 20 && area != goal->area; ++i) {
    const int32_t n = m.way_to_goal(at, area, goal->area, last_area, Mover::Avoid{}, *goal, allowed,
                                    allowed, nullptr, nullptr);
    if (!n) return false;
    const Q3AasWay& w = m.way(n);
    if (seen(w.start)) {
      target = w.start;
      return true;
    }
    if (seen(w.end) || w.area == goal->area) {
      target = w.end;
      return true;
    }
    last_area = area;
    area = w.area;
    at = w.end;
  }
  return false;
}

void q3_bot_add_avoid_spot(Q3BotMoveState& ms, sh::Vec3f at, float radius, int32_t kind) {
  if (kind == kQ3AvoidClear) {
    ms.spots.clear();
    return;
  }
  if (static_cast<int32_t>(ms.spots.size()) >= kMostSpots) return;
  ms.spots.push_back({at, radius, kind});
}

void q3_bot_reset_avoid_ways(Q3BotMoveState& ms) {
  ms.avoid_way = ms.avoid_tries = 0;
  ms.avoid_until = 0;
}

void q3_bot_reset_last_avoid_way(Q3BotMoveState& ms) {
  if (ms.avoid_until <= 0) return;
  ms.avoid_until = 0;
  if (ms.avoid_tries > 0) --ms.avoid_tries;
}

Q3BotModelKind q3_bot_model_kind(const char* classname) {
  struct Named {
    const char* name;
    Q3BotModelKind kind;
  };
  static constexpr Named kNamed[] = {{"func_bobbing", Q3BotModelKind::bob},
                                     {"func_plat", Q3BotModelKind::plat},
                                     {"func_door", Q3BotModelKind::door},
                                     {"func_static", Q3BotModelKind::still}};
  for (const Named& n : kNamed) {
    const char* a = n.name;
    const char* b = classname;
    while (*a && *b &&
           std::tolower(static_cast<unsigned char>(*a)) ==
               std::tolower(static_cast<unsigned char>(*b))) {
      ++a;
      ++b;
    }
    if (*a == 0 && *b == 0) return n.kind;
  }
  return Q3BotModelKind::other;
}

}  // namespace shooters_edge::server
