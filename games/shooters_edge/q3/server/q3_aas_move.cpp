// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bot moves foreseen (q3_aas_move.hpp): the frame loop of the foresight, split
// into the frame's speed, its slides and the events checked after it, and the small tests.
//
// ge:summary Quake III Arena's bot moves foreseen: the frame loop, slides, steps and stop events
// ge:keywords q3 aas bot-move predict-movement slide step-up hard-landing gap-ahead
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_aas_move.hpp"

#include <algorithm>

#include <cmath>
#include <cstdlib>

#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;

constexpr int32_t kMostCrossings = 20, kMostSlides = 20;
constexpr int32_t kLiquids = gc::kQ3Lava | gc::kQ3Slime | gc::kQ3Water;
constexpr sh::Vec3f kUp{0, 0, 1};

const Q3AasPlane& plane_at(const Q3Aas& aas, int32_t n) {
  static const Q3AasPlane none{};
  return n >= 0 && static_cast<size_t>(n) < aas.planes.size() ? aas.planes[static_cast<size_t>(n)]
                                                              : none;
}

const Q3AasAreaSettings& settings_at(const Q3Aas& aas, int32_t area) {
  static const Q3AasAreaSettings none{};
  return area > 0 && static_cast<size_t>(area) < aas.settings.size()
             ? aas.settings[static_cast<size_t>(area)]
             : none;
}

int32_t contents_at(const Q3AasWorld& world, sh::Vec3f p) {
  return world.contents ? world.contents(world.context, p) : 0;
}

// Ground friction on the flat part of a per-second velocity.
void rub(sh::Vec3f& v, float friction, float stop_speed, float dt) {
  const float speed = sh::root_of(v.x * v.x + v.y * v.y);
  if (speed == 0) return;
  const float control = speed < stop_speed ? stop_speed : speed;
  float kept = speed - dt * control * friction;
  if (kept < 0) kept = 0;
  kept /= speed;
  v.x *= kept;
  v.y *= kept;
}

// Speed added towards `dir` up to `wish_speed`.
void push(sh::Vec3f& v, float dt, sh::Vec3f dir, float wish_speed, float accel) {
  const float missing = wish_speed - sh::dot(v, dir);
  if (missing <= 0) return;
  float add = accel * dt * wish_speed;
  if (add > missing) add = missing;
  v = sh::mad(v, add, dir);
}

// The foresight's running state: where the body is and its velocity per frame.
struct Body {
  sh::Vec3f at, step;  // `step`: this frame's velocity times the frame time
  int32_t presence = 0;
  bool on_ground = false;
  int32_t jumped = -1;  // the frame of the last jump
};

// One finished foresight, filled the same way whichever event stopped it.
void finish(Q3AasMove& out, const Body& b, sh::Vec3f end, int32_t area, int32_t event, int32_t n,
            float dt, const Q3AasHit* hit, bool per_frame_velocity = false) {
  out.end = end;
  out.end_area = area;
  out.velocity = per_frame_velocity ? b.step : b.step * (1 / dt);
  out.stopped_by = event;
  out.presence = b.presence;
  out.end_contents = 0;
  out.time = static_cast<float>(n) * dt;
  out.frames = n;
  if (hit) out.hit = *hit;
}

// The box a body of `presence` touches when its origin is inside it: `mins`..`maxs` grown by the
// body's own box.
struct GrownBox {
  sh::Vec3f lo, hi;
};
GrownBox grown(int32_t presence, sh::Vec3f mins, sh::Vec3f maxs) {
  sh::Vec3f body_lo, body_hi;
  ge::gen3::aas_presence_box(presence, body_lo, body_hi);
  return {mins - body_hi, maxs - body_lo};
}

// Whether the line's span along every axis overlaps the box's: if not, it cannot meet the box.
bool spans_overlap(const GrownBox& g, sh::Vec3f from, sh::Vec3f to) {
  int overlapping = 0;
  for (int k = 0; k < 3; ++k)
    overlapping += std::max(from[k], to[k]) >= g.lo[k] && std::min(from[k], to[k]) <= g.hi[k];
  return overlapping == 3;
}

// Where along the line it crosses the face of the box across axis `k` that faces the start
// (the low face when moving up the axis); not a number when the line runs along the face.
float crossing(const GrownBox& g, sh::Vec3f from, sh::Vec3f to, int k) {
  const float face = to[k] > from[k] ? g.lo[k] : g.hi[k];
  const float near = from[k] - face;
  return near / (near - (to[k] - face));
}

// Whether the point at `t` along the line lies strictly within the face across axis `k`.
bool within_face(const GrownBox& g, sh::Vec3f from, sh::Vec3f to, int k, float t) {
  for (int other : {(k + 1) % 3, (k + 2) % 3}) {
    const float at = from[other] + (to[other] - from[other]) * t;
    if (!(at > g.lo[other] && at < g.hi[other])) return false;
  }
  return true;
}

// Whether a body's line from `from` to `to` meets the box `mins`..`maxs`: the first of the faces,
// taken x, y, z, that the line crosses inside its edges is where it stops.
bool meets_box(Q3AasHit& hit, sh::Vec3f from, sh::Vec3f to, int32_t presence, sh::Vec3f mins,
               sh::Vec3f maxs) {
  const GrownBox g = grown(presence, mins, maxs);
  hit.end = to;
  hit.fraction = 1;
  if (!spans_overlap(g, from, to)) return false;
  for (int k = 0; k < 3; ++k) {
    const float t = crossing(g, from, to, k);
    if (!within_face(g, from, to, k, t)) continue;
    hit = Q3AasHit{};
    hit.fraction = t;
    hit.end = from + (to - from) * t;
    return true;
  }
  return false;
}

}  // namespace

Q3AasPhysics q3_aas_physics_from(const Q3BotSettings& settings) {
  const auto n = [&](std::string_view name) { return q3_bot_setting_number(settings, name); };
  Q3AasPhysics p;
  p.friction = n("phys_friction");
  p.stop_speed = n("phys_stopspeed");
  p.gravity = n("phys_gravity");
  p.water_friction = n("phys_waterfriction");
  p.water_gravity = n("phys_watergravity");
  p.max_velocity = n("phys_maxvelocity");
  p.max_walk = n("phys_maxwalkvelocity");
  p.max_crouch = n("phys_maxcrouchvelocity");
  p.max_swim = n("phys_maxswimvelocity");
  p.walk_accel = n("phys_walkaccelerate");
  p.air_accel = n("phys_airaccelerate");
  p.swim_accel = n("phys_swimaccelerate");
  p.max_step = n("phys_maxstep");
  p.max_steepness = n("phys_maxsteepness");
  p.max_water_jump = n("phys_maxwaterjump");
  p.max_barrier = n("phys_maxbarrier");
  p.jump_speed = n("phys_jumpvel");
  return p;
}

bool q3_aas_swimming(const Q3AasWorld& world, sh::Vec3f origin) {
  origin.z -= 2;
  return (contents_at(world, origin) & kLiquids) != 0;
}

bool q3_aas_on_ground(const Q3Aas& aas, const Q3AasLinks* links, const Q3AasPhysics& physics,
                      sh::Vec3f origin, int32_t presence, int32_t pass) {
  const Q3AasHit hit =
      ge::gen3::aas_trace(aas, origin, {origin.x, origin.y, origin.z - 10}, presence, links, pass);
  if (hit.start_solid || hit.fraction >= 1) return false;
  if (origin.z - hit.end.z > 10) return false;
  return sh::dot(plane_at(aas, hit.plane).normal, kUp) >= physics.max_steepness;
}

bool q3_aas_against_ladder(const Q3Aas& aas, sh::Vec3f origin) {
  // Nudged about a little when the point itself is in no area.
  static constexpr float kNudges[4][2] = {{1, 0}, {0, 1}, {-2, 0}, {0, -2}};
  sh::Vec3f probe = origin;
  int32_t area = ge::gen3::aas_area_at(aas, probe);
  for (int i = 0; i < 4 && area == 0; ++i) {
    probe.x += kNudges[i][0];
    probe.y += kNudges[i][1];
    area = ge::gen3::aas_area_at(aas, probe);
  }
  if (area == 0) return false;
  const Q3AasAreaSettings& s = settings_at(aas, area);
  if (!(s.flags & kQ3AasLadder) || !(s.presence & kQ3AasPresenceStand)) return false;
  const Q3AasArea& a = aas.areas[static_cast<size_t>(area)];
  for (int32_t i = 0; i < a.face_count; ++i) {
    const int32_t signed_face =
        aas.face_index[static_cast<size_t>(a.first_face) + static_cast<size_t>(i)];
    const Q3AasFace& face = aas.faces[static_cast<size_t>(std::abs(signed_face))];
    if (!(face.flags & kQ3AasFaceLadder)) continue;
    const Q3AasPlane& plane = plane_at(aas, face.plane ^ (signed_face < 0 ? 1 : 0));
    // Within three units of the ladder's plane (the distance cut to whole units), and on it.
    const int away = static_cast<int>(sh::dot(plane.normal, origin) - plane.dist);
    if (std::abs(away) >= 3) continue;
    if (ge::gen3::aas_inside_face(aas, face, plane_at(aas, face.plane).normal, origin, 0.1f))
      return true;
  }
  return false;
}

bool q3_aas_predict(const Q3Aas& aas, const Q3AasLinks* links, const Q3AasWorld& world,
                    const Q3AasPhysics& physics, const Q3AasMoveAsk& ask, Q3AasMove& out) {
  out = Q3AasMove{};
  const float dt = ask.frame_time > 0 ? ask.frame_time : 0.1f;
  const float jump = physics.jump_speed * dt;
  const int32_t stop = ask.stop;
  Body b;
  b.at = ask.origin;
  b.at.z += 0.25f;
  b.step = ask.velocity * dt;
  b.presence = ask.presence;
  b.on_ground = ask.on_ground;
  Q3AasHit hit{};
  hit.fraction = 0;
  int32_t n = 0;
  for (; n < ask.frames; ++n) {
    const bool swimming = q3_aas_swimming(world, b.at);
    const float gravity = swimming ? physics.water_gravity : physics.gravity;
    const double fall = static_cast<double>(gravity) * 0.1 * static_cast<double>(dt);
    b.step.z = static_cast<float>(static_cast<double>(b.step.z) - fall);
    if (b.on_ground || swimming) {
      // As shipped: the water friction on the ground and the ground friction in water.
      sh::Vec3f v = b.step * (1 / dt);
      rub(v, swimming ? physics.friction : physics.water_friction, physics.stop_speed, dt);
      b.step = v * dt;
    }
    bool crouch = false;
    if (n < ask.wish_frames) {
      float top = physics.max_walk, accel = physics.air_accel;
      sh::Vec3f dir = ask.wish;
      if (b.on_ground) {
        if (ask.wish.z < -300) {
          crouch = true;
          top = physics.max_crouch;
        }
        if (!swimming && ask.wish.z > 1) {
          b.step.z = static_cast<float>(static_cast<double>(jump) - fall + 5);
          b.jumped = n;
        } else {
          accel = physics.walk_accel;
        }
      }
      if (swimming) {
        top = physics.max_swim;
        accel = physics.swim_accel;
      } else {
        dir.z = 0;
      }
      float wish_speed = sh::normalize(dir);
      if (wish_speed > top) wish_speed = top;
      sh::Vec3f v = b.step * (1 / dt);
      push(v, dt, dir, wish_speed, accel);
      b.step = v * dt;
    }
    if (crouch) {
      b.presence = kQ3AasPresenceCrouch;
    } else if (b.presence == kQ3AasPresenceCrouch &&
               (ge::gen3::aas_presence_at(aas, b.at) & kQ3AasPresenceStand)) {
      b.presence = kQ3AasPresenceStand;
    }
    const sh::Vec3f frame_start = b.at;
    sh::Vec3f left = b.step;
    int32_t slides = 0;
    do {
      const sh::Vec3f aim = b.at + left;
      hit = ge::gen3::aas_trace(aas, b.at, aim, b.presence, links, ask.entity);
      if (stop & (q3se::kEnterArea | q3se::kJumpPad | q3se::kTeleporter | q3se::kClusterPortal)) {
        for (const Q3AasCrossing& c :
             ge::gen3::aas_trace_areas(aas, b.at, hit.end, kMostCrossings)) {
          const int32_t what = settings_at(aas, c.area).contents;
          int32_t event = 0;
          if ((stop & q3se::kEnterArea) && c.area == ask.stop_area)
            event = q3se::kEnterArea;
          else if ((stop & q3se::kJumpPad) && n > 0 && (what & kQ3AasJumpPad))
            event = q3se::kJumpPad;
          else if ((stop & q3se::kTeleporter) && (what & kQ3AasTeleporter))
            event = q3se::kTeleporter;
          else if ((stop & q3se::kClusterPortal) && (what & kQ3AasClusterPortal))
            event = q3se::kClusterPortal;
          if (event) {
            finish(out, b, c.at, c.area, event, n, dt, &hit);
            return true;
          }
        }
      }
      if ((stop & q3se::kHitBox) &&
          meets_box(hit, b.at, hit.end, b.presence, ask.box_mins, ask.box_maxs)) {
        finish(out, b, hit.end, ge::gen3::aas_area_at(aas, hit.end), q3se::kHitBox, n, dt, &hit);
        return true;
      }
      b.at = hit.end;
      if (hit.fraction < 1) {
        const Q3AasPlane& plane = plane_at(aas, hit.plane);
        if ((stop & q3se::kGroundInArea) && sh::dot(plane.normal, kUp) > physics.max_steepness) {
          const sh::Vec3f above{b.at.x, b.at.y, b.at.z + 0.5f};
          if (ge::gen3::aas_area_at(aas, above) == ask.stop_area) {
            finish(out, b, above, ask.stop_area, q3se::kGroundInArea, n, dt, &hit);
            return true;
          }
        }
        bool stepped = false;
        // A wall, and no jump in the last two frames: try stepping up onto it.
        if (plane.normal.z == 0 && (b.jumped < 0 || n - b.jumped > 2)) {
          const sh::Vec3f low = sh::mad(b.at, -0.25f, plane.normal);
          const sh::Vec3f high{low.x, low.y, low.z + physics.max_step};
          const Q3AasHit onto = ge::gen3::aas_trace(aas, high, low, b.presence, links, ask.entity);
          if (!onto.start_solid &&
              sh::dot(plane_at(aas, onto.plane).normal, kUp) > physics.max_steepness) {
            left = aim - onto.end;
            left.z = 0;
            b.step.z = 0;
            b.at.z = onto.end.z;
            stepped = true;
          }
        }
        if (!stepped) {
          left = sh::mad(left, -sh::dot(left, plane.normal), plane.normal);
          const sh::Vec3f before = b.step;
          b.step = sh::mad(b.step, -sh::dot(b.step, plane.normal), plane.normal);
          if (sh::dot(plane.normal, kUp) > physics.max_steepness) b.on_ground = true;
          if (stop & q3se::kHardLanding) {
            double drop = 0;
            if (before.z < 0 && b.step.z > before.z && !b.on_ground)
              drop = before.z;
            else if (b.on_ground)
              drop = static_cast<double>(b.step.z - before.z);
            if (drop != 0) {
              drop = static_cast<float>(drop * 10);
              drop = static_cast<float>(drop * drop * 0.0001);
              if (swimming) drop = 0;
              if (drop > 40) {
                finish(out, b, b.at, ge::gen3::aas_area_at(aas, b.at), q3se::kHardLanding, n, dt,
                       &hit, true);
                return true;
              }
            }
          }
        }
      }
      if (++slides > kMostSlides) return false;
    } while (hit.fraction < 1);
    if (b.step.z <= 10) {
      // Falling or level: a liquid at the feet, by the world or by the area.
      const int32_t feet = contents_at(world, {b.at.x, b.at.y, b.at.z - 22});
      const int32_t area = ge::gen3::aas_area_at(aas, b.at);
      const int32_t holds = settings_at(aas, area).contents;
      int32_t event = 0;
      if ((feet & gc::kQ3Lava) || (holds & kQ3AasLava)) event |= q3se::kEnterLava;
      if ((feet & gc::kQ3Slime) || (holds & kQ3AasSlime)) event |= q3se::kEnterSlime;
      if ((feet & gc::kQ3Water) || (holds & kQ3AasWater)) event |= q3se::kEnterWater;
      if (event & stop) {
        finish(out, b, b.at, area, event & stop, n, dt, nullptr);
        out.end_contents = feet;
        return true;
      }
    }
    b.on_ground = q3_aas_on_ground(aas, links, physics, b.at, b.presence, ask.entity);
    if (b.on_ground) {
      if (stop & q3se::kHitGround) {
        finish(out, b, b.at, ge::gen3::aas_area_at(aas, b.at), q3se::kHitGround, n, dt, &hit);
        return true;
      }
    } else if (stop & q3se::kLeaveGround) {
      finish(out, b, b.at, ge::gen3::aas_area_at(aas, b.at), q3se::kLeaveGround, n, dt, &hit);
      return true;
    } else if (stop & q3se::kGap) {
      // Nothing to stand on within a step below: stop where the frame began.
      const sh::Vec3f deep{b.at.x, b.at.y, b.at.z - (48 + physics.max_barrier)};
      const Q3AasHit down = ge::gen3::aas_trace(aas, b.at, deep, kQ3AasPresenceCrouch, nullptr, -1);
      if (!down.start_solid && down.end.z < b.at.z - physics.max_step - 1 &&
          !(contents_at(world, deep) & gc::kQ3Water)) {
        finish(out, b, frame_start, ge::gen3::aas_area_at(aas, frame_start), q3se::kGap, n, dt,
               &hit);
        return true;
      }
    }
  }
  finish(out, b, b.at, ge::gen3::aas_area_at(aas, b.at), 0, n, dt, nullptr);
  return true;
}

sh::Vec3f q3_aas_jump_run_start(const Q3Aas& aas, const Q3AasWorld& world,
                                const Q3AasPhysics& physics, const Q3AasWay& way) {
  sh::Vec3f back{way.start.x - way.end.x, way.start.y - way.end.y, 0};
  sh::normalize(back);
  Q3AasMoveAsk ask;
  ask.origin = way.start;
  ask.origin.z += 1;
  ask.wish = back * 400;
  ask.wish_frames = 1;
  ask.frames = 2;
  ask.stop =
      q3se::kEnterWater | q3se::kEnterSlime | q3se::kEnterLava | q3se::kHardLanding | q3se::kGap;
  Q3AasMove move;
  q3_aas_predict(aas, nullptr, world, physics, ask, move);
  if (move.stopped_by & (q3se::kEnterSlime | q3se::kEnterLava | q3se::kHardLanding))
    return ask.origin;
  return move.end;
}

float q3_aas_weapon_jump_speed(const Q3AasWorld& world, const Q3AasPhysics& physics,
                               sh::Vec3f origin, float radius_damage) {
  // Fired straight down from the hand: 8 forward, 8 right and 8 down of an eye 8 up.
  const sh::ViewAxes axes = sh::angle_vectors({90, 0, 0});
  sh::Vec3f from = origin;
  from.z += 8;
  from = from + axes.forward * 8 + axes.right * 8;
  from.z -= 8;
  const sh::Vec3f to = sh::mad(from, 500, axes.forward);
  Q3AasWorldHit blast;
  blast.end = to;
  if (world.trace) world.trace(world.context, from, {}, {}, to, 1, gc::kQ3Solid, blast);
  // Half the blast's damage at the body's middle, as knockback on a body of mass 200.
  const sh::Vec3f middle = sh::mad(origin, 0.5f, sh::Vec3f{0, 0, 8});
  float points = static_cast<float>(static_cast<double>(radius_damage) -
                                    0.5 * static_cast<double>(sh::length(blast.end - middle)));
  if (points < 0) points = 0;
  points = static_cast<float>(points * 0.5);
  sh::Vec3f away = origin - blast.end;
  sh::normalize(away);
  const float kick = static_cast<float>(1600.0 * static_cast<double>(points / 200));
  return away.z * kick + physics.jump_speed;
}

bool q3_aas_jump_run_speed(const Q3AasPhysics& physics, float up, sh::Vec3f from, sh::Vec3f to,
                           float& speed) {
  const double g = physics.gravity, rise = static_cast<double>(up) / g;
  const float peak = static_cast<float>(0.5 * g * rise * rise);
  const float fall = from.z + peak - to.z;
  speed = physics.max_velocity;
  if (fall < 0) return false;
  const float down = static_cast<float>(std::sqrt(static_cast<double>(fall) / (0.5 * g)));
  const float airborne = static_cast<float>(static_cast<double>(down) + rise);
  if (airborne == 0.0f) return false;
  const float flat =
      sh::root_of((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y));
  const float need = flat / airborne;
  if (need > physics.max_velocity) return false;
  speed = need;
  return true;
}

bool q3_aas_drop_to_floor(const Q3AasWorld& world, sh::Vec3f& origin, sh::Vec3f mins,
                          sh::Vec3f maxs) {
  if (!world.trace) return false;
  Q3AasWorldHit hit;
  world.trace(world.context, origin, mins, maxs, {origin.x, origin.y, origin.z - 100}, 0,
              gc::kQ3Solid, hit);
  if (hit.start_solid) return false;
  origin = hit.end;
  return true;
}

}  // namespace shooters_edge::server
