// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The bots moving, what the mover asks of the world (bot_move.hpp): ways and
// areas, traces and contents, movers and their ends, the gap ahead, the barrier jump, blocked
// checks, the ground stood on, air control and the ways avoided.
//
// ge:summary The bots moving: the world's answers (traces, movers, gaps, blocks,
// ge:summary avoids)
// ge:keywords bot-move gap-distance barrier-jump air-control avoid-ways check-blocked
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "gen3/bot_move_internal.hpp"

namespace ge::gen3 {

using namespace detail::bot_moving;

namespace detail::bot_moving {

const AasWay& Mover::way(int32_t n) const {
  static const AasWay none{};
  return n > 0 && static_cast<size_t>(n) < aas.ways.size() ? aas.ways[static_cast<size_t>(n)]
                                                           : none;
}

const AasAreaSettings& Mover::settings(int32_t area) const {
  static const AasAreaSettings none{};
  return area > 0 && static_cast<size_t>(area) < aas.settings.size()
             ? aas.settings[static_cast<size_t>(area)]
             : none;
}

AasWorldHit Mover::trace(sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to, int32_t pass,
                         int32_t mask) const {
  AasWorldHit hit;
  hit.end = to;
  if (lib.world.trace) lib.world.trace(lib.world.context, from, mins, maxs, to, pass, mask, hit);
  return hit;
}

int32_t Mover::contents(sh::Vec3f p) const {
  return lib.world.contents ? lib.world.contents(lib.world.context, p) : 0;
}

AasHit Mover::body_line(sh::Vec3f from, sh::Vec3f to, int32_t presence, int32_t pass) const {
  return aas_trace(aas, from, to, presence, &lib.links, pass);
}

const BotModel& Mover::model(int32_t n) const {
  static const BotModel none{};
  const std::vector<BotModel>& all = lib.entities.models;
  return n >= 0 && static_cast<size_t>(n) < all.size() ? all[static_cast<size_t>(n)] : none;
}

bool Mover::mover_origin(int32_t n, sh::Vec3f& at) const {
  return bot_mover_origin(lib.entities, n, at);
}

// Whether the bot stands on the way's mover.
bool Mover::on_mover(const AasWay& w) const {
  const int32_t n = model_of(w);
  const BotModel& m = model(n);
  sh::Vec3f at;
  if (!mover_origin(n, at)) return false;
  for (int i = 0; i < 2; ++i) {
    if (ms.origin[i] > at[i] + m.maxs[i] + 16) return false;
    if (ms.origin[i] < at[i] + m.mins[i] - 16) return false;
  }
  const sh::Vec3f from{ms.origin.x, ms.origin.y, ms.origin.z + 24};
  const sh::Vec3f to{ms.origin.x, ms.origin.y, ms.origin.z - 48};
  const AasWorldHit hit = trace(from, {-16, -16, -8}, {16, 16, 8}, to, ms.entity, kSolidMask);
  return !hit.start_solid && !hit.all_solid && hit.entity != kAasNoEntity &&
         entity_model(hit.entity) == n;
}

// Whether the mover's top is below the way's start (the plat is down).
bool Mover::mover_down(const AasWay& w) const {
  const int32_t n = model_of(w);
  sh::Vec3f at;
  if (!mover_origin(n, at)) return false;
  return at.z + model(n).maxs.z < w.start.z;
}

// The middle of the mover at the height of the way's start.
sh::Vec3f Mover::mover_bottom(const AasWay& w) const {
  const int32_t n = model_of(w);
  const BotModel& m = model(n);
  sh::Vec3f at{};
  mover_origin(n, at);
  sh::Vec3f c = sh::mad(at, 0.5f, m.mins + m.maxs);
  c.z = w.start.z;
  return c;
}

// A bobbing platform's two ends along its axis, and where its middle is now.
void Mover::bob_ends(const AasWay& w, sh::Vec3f& start, sh::Vec3f& end, sh::Vec3f& now) const {
  const int32_t n = model_of(w);
  if (!mover_origin(n, now)) {
    start = end = {};
    return;
  }
  const BotModel& m = model(n);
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

// Whether a train's leg way has its platform beside the way's start, across the leg's axis: its
// sides within reach and its top about the start's feet (ways of other movers always are).
bool Mover::beside_start(const AasWay& w) const {
  const int32_t flags = w.face >> 16;
  if (!(flags & kBotTrainLeg)) return true;
  const int32_t n = model_of(w);
  sh::Vec3f at;
  if (!mover_origin(n, at)) return false;
  const BotModel& m = model(n);
  const int axis = (flags & 1) ? 0 : (flags & 2) ? 1 : 2;
  for (int i = 0; i < 2; ++i) {
    if (i == axis) continue;
    if (w.start[i] < at[i] + m.mins[i] - kLegReach || w.start[i] > at[i] + m.maxs[i] + kLegReach)
      return false;
  }
  const float top = at.z + m.maxs.z;
  return axis == 2 || (w.start.z >= top - kLegBelow && w.start.z <= top + kLegAbove);
}

// Distance ahead to a drop deeper than a step that the bot would fall into (0: none within
// 100 units; 1 when there is no floor right below).
float Mover::gap_distance(sh::Vec3f origin, sh::Vec3f dir, int32_t pass) const {
  const AasHit below =
      body_line(origin, {origin.x, origin.y, origin.z - 60}, kAasPresenceCrouch, pass);
  if (below.fraction >= 1) return 1;
  float floor = below.end.z + 1;
  for (int step = 1; step <= 12; ++step) {  // every 8 units out to 96
    const float d = 8.0f * static_cast<float>(step);
    sh::Vec3f from = sh::mad(origin, d, dir);
    from.z = floor + 24;
    const sh::Vec3f to{from.x, from.y, from.z - (48 + lib.barrier)};
    const AasHit hit = body_line(from, to, kAasPresenceCrouch, pass);
    if (hit.start_solid) continue;
    if (hit.end.z < floor - lib.step - 8) {
      if (contents(hit.end - sh::Vec3f{0, 0, 20}) & kContentsWater) break;
      return d;
    }
    floor = hit.end.z;
  }
  return 0;
}

// A barrier ahead the bot can jump onto: jumps towards it and answers true.
bool Mover::barrier_jump(sh::Vec3f dir, float speed) {
  const sh::Vec3f top{ms.origin.x, ms.origin.y, ms.origin.z + lib.barrier};
  AasHit up = body_line(ms.origin, top, kAasPresenceStand, ms.entity);
  if (up.start_solid || up.end.z - ms.origin.z < lib.step) return false;
  sh::Vec3f flat{dir.x, dir.y, 0};
  sh::normalize(flat);
  sh::Vec3f over = sh::mad(ms.origin, ms.think_time * speed * 0.5f, flat);
  over.z = up.end.z;
  const AasHit across = body_line(up.end, over, kAasPresenceStand, ms.entity);
  if (across.start_solid) return false;
  const sh::Vec3f down{across.end.x, across.end.y, ms.origin.z};
  const AasHit land = body_line(across.end, down, kAasPresenceStand, ms.entity);
  if (land.start_solid || land.fraction >= 1) return false;
  if (land.end.z - ms.origin.z < lib.step) return false;
  act(botact::kJump);
  move(flat, speed);
  ms.flags |= botmfl::kBarrierJump;
  return true;
}

// An entity three units ahead, or one stood on outside any area with ways.
void Mover::check_blocked(sh::Vec3f dir, bool check_floor, BotMoveResult& r) const {
  sh::Vec3f mins, maxs;
  aas_presence_box(ms.presence, mins, maxs);
  if (std::fabs(sh::dot(dir, kUp)) < 0.7f) {
    mins.z += lib.step;  // the bot can step onto what is lower
    maxs.z -= 10;        // and duck a little under a low ceiling
  }
  const AasWorldHit ahead = trace(ms.origin, mins, maxs, sh::mad(ms.origin, 3, dir), ms.entity,
                                  kSolidMask | kContentsBody);
  if (!ahead.start_solid && ahead.entity != kAasWorldEntity && ahead.entity != kAasNoEntity) {
    r.blocked = true;
    r.blocker = ahead.entity;
    return;
  }
  if (!check_floor || has_ways(ms.area)) return;
  aas_presence_box(ms.presence, mins, maxs);
  const AasWorldHit under =
      trace(ms.origin, mins, maxs, sh::mad(ms.origin, -3, kUp), ms.entity, kSolidMask);
  if (!under.start_solid && under.entity != kAasWorldEntity && under.entity != kAasNoEntity) {
    r.blocked = true;
    r.blocker = under.entity;
    r.flags |= botmr::kOnObstacle;
  }
}

// The entity the bot stands on (not the world), or -1.
int32_t Mover::stood_on() const {
  sh::Vec3f mins, maxs;
  aas_presence_box(ms.presence, mins, maxs);
  const AasWorldHit hit =
      trace(ms.origin, mins, maxs, sh::mad(ms.origin, -3, kUp), ms.entity, kSolidMask);
  if (!hit.start_solid && hit.entity != kAasWorldEntity && hit.entity != kAasNoEntity)
    return hit.entity;
  return -1;
}

// Steering in the air towards `goal` while falling: false when it never comes down to it in
// half a second.
bool Mover::air_control(sh::Vec3f goal, sh::Vec3f& dir, float& speed) const {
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

bool Mover::travel_allowed(const AasWay& w, int32_t allowed) const {
  int32_t need = tfl_of(static_cast<Travel>(kind_of(w)));
  if (w.kind & kTravelNotRed) need |= tfl::kNotRed;
  if (w.kind & kTravelNotBlue) need |= tfl::kNotBlue;
  if (need & ~allowed) return false;
  const size_t a = static_cast<size_t>(w.area);
  const int32_t entering = a < lib.routes.area_tfl.size() ? lib.routes.area_tfl[a] : 0;
  return (entering & ~allowed) == 0;
}

// Which avoid spot (if any) the way leads through: kAvoidAlways wins at once.
int32_t Mover::avoided_by(sh::Vec3f origin, const AasWay& w,
                          const std::vector<BotAvoidSpot>& spots) const {
  const bool between = checks_between(kind_of(w));
  int32_t found = kAvoidClear;
  for (const BotAvoidSpot& spot : spots) {
    const float r2 = spot.radius * spot.radius;
    // The spot lies within reach of a stretch and nearer it than the stretch's own start.
    const auto blocks = [&](float d2, sh::Vec3f from) {
      return d2 < r2 && length_sq(from - spot.at) > d2;
    };
    const float to_way = segment_distance_sq(spot.at, origin, w.start);
    const bool on_way = between ? blocks(segment_distance_sq(spot.at, w.start, w.end), w.start)
                                : blocks(to_way, w.start);
    if (blocks(to_way, origin) || on_way) found = spot.kind;
    if (found == kAvoidAlways) break;
  }
  return found;
}

// The way out of `area` quickest to the goal, or 0.
int32_t Mover::way_to_goal(sh::Vec3f origin, int32_t area, int32_t last_goal_area,
                           int32_t last_area, const Avoid& avoid, const BotGoal& goal,
                           int32_t allowed, int32_t move_allowed,
                           const std::vector<BotAvoidSpot>* spots, int32_t* flags) {
  if (area == 0) return 0;
  if ((settings(area).contents & kAasDoNotEnter) ||
      (settings(goal.area).contents & kAasDoNotEnter)) {
    allowed |= tfl::kDoNotEnter;
    move_allowed |= tfl::kDoNotEnter;
  }
  const AasAreaSettings& s = settings(area);
  int32_t best = 0, best_time = 0;
  for (int32_t n = s.first_way; n < s.first_way + s.way_count; ++n) {
    if (avoid.way == n && avoid.until >= lib.time && avoid.tries > kAvoidTries) continue;
    const AasWay& w = way(n);
    // Never straight back while the goal is the same.
    if (last_goal_area == goal.area && w.area == last_area) continue;
    if (!travel_allowed(w, move_allowed)) continue;
    int32_t time = 0, first = 0;
    if (!aas_route(lib.routes, w.area, &w.end, goal.area, allowed, time, first) || time == 0)
      continue;
    if (spots && avoided_by(origin, w, *spots) != kAvoidClear) {
      if (flags) *flags |= botmr::kBlockedBySpot;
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

void Mover::avoid_later(int32_t n) {
  if (ms.avoid_way == n) {
    ms.avoid_tries = ms.avoid_until > lib.time ? ms.avoid_tries + 1 : 1;
    ms.avoid_until = lib.time + kAvoidFor;
  } else if (ms.avoid_until < lib.time) {
    ms.avoid_way = n;
    ms.avoid_until = lib.time + kAvoidFor;
    ms.avoid_tries = 1;
  }
}

}  // namespace detail::bot_moving

}  // namespace ge::gen3
