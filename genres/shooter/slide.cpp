// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake's collision set and the classic move's side of the seam (slide.hpp states the rules).
//
// ge:summary Quake's collision set: its turning rule, the raised try, the ground under the feet
// ge:keywords slide_move step_slide_move clip_velocity turning-rule planes stepsize find-ground
// ge:keywords q1_collision carry hand_over
// ge:skill shooter
// ge:test tests/shooter_slide_test.cpp tests/shooter_pmove_test.cpp
#include "shooter/slide.hpp"

#include "brush/trace.hpp"

namespace ge::shooter {

namespace {

constexpr float kStepHeight = 18;
constexpr float kReach = 1;
constexpr float kThrownAt = 180;  // rising faster than this is never on the ground
constexpr double kFloorZ = 0.7;   // a plane whose normal z reaches this is ground

// Quake's turning rule (slide_legs.hpp): a box that starts in a solid stops and counts as having
// met a floor and a wall; distance made forgets the planes held; each plane held turns the
// velocity the slide set out with, nothing taken off but the part into the plane.
struct Turning {
  static constexpr int kLegs = 4;
  HeldPlanes held;
  Vec3f set_out;
  bool same_plane = false;

  bool traps(const CollideTrace& hit) const { return hit.start_solid || hit.all_solid; }
  void trapped(CollideBody& b) const {
    b.velocity = {};
    b.blocked = kCollideFloor | kCollideWall;
  }
  void moved() { held.forget(); }
  Turn turn(CollideBody& b, Vec3f normal) {
    if (held.full()) {
      b.velocity = {};
      return Turn::halt;
    }
    // A trace through brushes stops short of a plane, so a slide along it can meet the same
    // plane again at no distance: the velocity is pushed off it by its normal instead of the
    // plane counted twice (two equal planes cross to nothing and would stop the player dead).
    // A hull map's trace never does this, so its slide is left exactly as it was.
    if (same_plane && held.faces(normal)) {
      b.velocity = b.velocity + normal;
      return Turn::on;
    }
    held.hold(normal);
    return turn_to_first_freeing(b, held, set_out, 1, false);
  }
  // A timed state leaves the slide with the velocity it came with.
  void finish(CollideBody& b) const {
    if (b.timed) b.velocity = set_out;
  }
};

// Returns the kCollide* bits of the planes hit.
int slide(CollideBody& b) {
  Turning rule;
  rule.set_out = b.velocity;
  rule.same_plane = (b.options & kCollideSamePlane) != 0;
  b.blocked = 0;
  slide_legs(b, rule);
  return b.blocked;
}

// Returns the plain slide's bits. `ledge`: the air's held step (`kCollideAirLedge`).
int step_slide(CollideBody& b, bool ledge) {
  const Vec3f start_o = b.origin;
  const Vec3f start_v = b.velocity;
  const int blocked = slide(b);
  if (blocked == 0) return blocked;

  float stepsize = kStepHeight;
  if (ledge) {
    if ((blocked & kCollideWall) == 0) return blocked;
    // The ground under the player bounds the climb: the whole step stays within 18 of it.
    const Vec3f from = start_v.z < 0 ? b.origin : start_o;
    const CollideTrace tr = b.sweep(from, {from.x, from.y, from.z - kStepHeight});
    if (tr.fraction == 1 || tr.normal.z < kFloorZ) return blocked;
    stepsize = kStepHeight - (from.z - tr.end.z);
  }

  const Vec3f down_o = b.origin;
  const Vec3f down_v = b.velocity;

  // Up by the step, across again, and back down.
  b.origin = start_o;
  b.velocity = start_v;
  {
    const CollideTrace tr = b.sweep(b.origin, {b.origin.x, b.origin.y, b.origin.z + stepsize});
    if (!tr.start_solid && !tr.all_solid) b.origin = tr.end;
  }
  if (ledge && start_v.z < 0) b.velocity.z = 0;
  slide(b);

  bool use_down = false;
  {
    const CollideTrace tr = b.sweep(b.origin, {b.origin.x, b.origin.y, b.origin.z - stepsize});
    if (tr.fraction < 1 && tr.normal.z < kFloorZ) {
      use_down = true;
    } else {
      if (!tr.start_solid && !tr.all_solid) b.origin = tr.end;
      if (b.origin.z < start_o.z) use_down = true;
    }
  }
  if (!use_down) {
    const float dx = down_o.x - start_o.x, dy = down_o.y - start_o.y;
    const float ux = b.origin.x - start_o.x, uy = b.origin.y - start_o.y;
    if (dx * dx + dy * dy >= ux * ux + uy * uy) use_down = true;
  }
  if (use_down) {
    b.origin = down_o;
    b.velocity = down_v;
    return blocked;
  }

  b.velocity.z = down_v.z;
  if (ledge) {  // in the air and out of the water, as a ledge only ever is
    const float keep = 1 - 0.01f * (b.origin.z - start_o.z);
    b.velocity.x = b.velocity.x * keep;
    b.velocity.y = b.velocity.y * keep;
  }
  b.stepped = true;
  return blocked;
}

void set_move(CollideBody& b, CollideMedium medium, bool falling) {
  b.stepped = false;
  if (falling) b.velocity.z = b.velocity.z - b.fall;
  if (medium != CollideMedium::air || (b.options & kCollideAirStep))
    b.blocked = step_slide(b, false);
  else if (b.options & kCollideAirLedge)
    b.blocked = step_slide(b, true);
  else
    b.blocked = slide(b);
}

void set_find_ground(CollideBody& b) {
  b.ground_traced = false;
  if (b.velocity.z > kThrownAt) {
    b.ground = CollideGround::none;
    b.found = CollideFound::thrown;
    return;
  }
  const bool keeps = (b.options & kCollideKeepGround) != 0;
  if (keeps && b.ground != CollideGround::walk) {
    b.found = CollideFound::unasked;
    return;
  }
  const CollideTrace tr = b.sweep(b.origin, {b.origin.x, b.origin.y, b.origin.z - kReach});
  b.ground_trace = tr;
  b.ground_traced = true;
  if (tr.fraction < 1 && tr.normal.z >= kFloorZ) {
    b.ground = CollideGround::walk;
    b.found = CollideFound::walk;
  } else {
    b.ground = CollideGround::none;
    b.found = tr.fraction < 1 ? CollideFound::steep : CollideFound::open;
  }
  if (!keeps && b.ground == CollideGround::walk && b.settle && !tr.start_solid && !tr.all_solid)
    b.origin = tr.end;
}

constexpr CollisionSet kSet{
    .id = "q1",
    .trace_rules = ge::brush::TraceRules::q2,
    .options = kCollideSamePlane,
    .step = kStepHeight,
    .reach = kReach,
    .move = &set_move,
    .find_ground = &set_find_ground,
};

CollideTrace box_trace(void* ctx, Vec3f start, Vec3f end) {
  const Mover& m = *static_cast<const Mover*>(ctx);
  const HullTrace t = player_trace(m.world, start, end, m.mins, m.maxs);
  CollideTrace out;
  out.all_solid = t.allsolid;
  out.start_solid = t.startsolid;
  out.fraction = t.fraction;
  out.end = t.endpos;
  out.normal = t.plane.normal;
  out.entity = t.ent;
  out.surface_flags = t.surface_flags;
  out.contents = t.brush_bits;
  out.plane_dist = t.plane.dist;
  return out;
}

void box_touch(void* ctx, int entity, bool /*ground*/) {
  static_cast<Mover*>(ctx)->touches.add(entity);
}

// What a slide left in the box, back in the move's state.
void take_back(Mover& m) {
  const CollideBody& b = m.body;
  m.s.origin = b.origin;
  m.s.velocity = b.velocity;
  if (b.floor_entity != -1) {
    m.floor_ent = b.floor_entity;
    m.floor_normal = b.floor_normal;
  }
}

}  // namespace

Vec3f clip_velocity(Vec3f v, Vec3f normal, float overbounce) {
  const float backoff = dot(v, normal) * overbounce;
  Vec3f out;
  for (int i = 0; i < 3; i++) {
    out[i] = v[i] - normal[i] * backoff;
    if (out[i] > -0.1 && out[i] < 0.1) out[i] = 0;
  }
  return out;
}

const CollisionSet& q1_collision() { return kSet; }

const CollisionSet& collision_of(const Mover& m) {
  return m.set.collision ? *m.set.collision : kSet;
}

CollideBody& hand_over(Mover& m) {
  CollideBody& b = m.body;
  const MoveState& s = m.s;
  b.ctx = &m;
  b.trace = &box_trace;
  b.touch = &box_touch;
  b.origin = s.origin;
  b.velocity = s.velocity;
  b.seconds = m.dt;
  b.fall = s.entgravity * m.set.gravity * m.dt;
  b.timed = s.waterjump_time > 0;
  b.settle = s.type != MoveType::fly && s.waterlevel < 2;
  if (m.set.collision) {
    b.options = m.set.collision->options;
  } else {
    b.options = (m.set.airclimb ? kCollideAirStep : 0u) | (m.set.airstep ? kCollideAirLedge : 0u) |
                (m.set.pground ? kCollideKeepGround : 0u) |
                (m.brush_world ? kCollideSamePlane : 0u);
  }
  // The move's own word on the ground wins: a jump leaves it, a slide's floor may give it back.
  if (s.ground == -1) {
    if (b.ground == CollideGround::walk) b.ground = CollideGround::none;
  } else {
    b.ground = CollideGround::walk;
    b.ground_trace.normal = s.ground_normal;
  }
  b.floor_entity = -1;
  return b;
}

int carry(Mover& m, CollideMedium medium, bool falling) {
  CollideBody& b = hand_over(m);
  collision_of(m).move(b, medium, falling);
  take_back(m);
  return b.blocked;
}

int slide_move(Mover& m) {
  CollideBody& b = hand_over(m);
  const int blocked = slide(b);
  take_back(m);
  return blocked;
}

int step_slide_move(Mover& m, bool in_air) {
  CollideBody& b = hand_over(m);
  const int blocked = step_slide(b, in_air);
  take_back(m);
  return blocked;
}

}  // namespace ge::shooter
