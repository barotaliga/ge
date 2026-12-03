// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later)
// QUAKE II'S COLLISION, as a set any game's body runs (collision.hpp): the slide, the
// step, the ground. Precision: 32-bit floats in the order written; the 0.1 a clipped velocity's
// part is dropped under and the 0.7 a plane is walked on from are compared in double, and the
// quarter unit under the feet is taken off the height in double.
//
// The slide. Up to four legs along what is left of the step (slide_legs.hpp). A box that
// never leaves a solid loses its fall and the slide ends. Any distance made forgets the planes
// held; a plane met is held (five at most, then the player stops) and the velocity is turned
// along each plane held in turn, 1% off it, until one turn leaves it out of all the others; with
// none and exactly two planes it runs along their crease, else it stops. A velocity turned
// against the one the slide set out with stops (no jitter in a corner).
//
// The step. Everywhere, the air too (unless the body's switch says a plain slide there): the
// slide, then the same move from 18 up and 18 back down; the try that got farther across is kept,
// the raised one never when it lands on a plane steeper than 0.7, and it takes the plain one's
// vertical speed. Gravity acts before the slide.
//
// The ground. A quarter unit under the box, never while rising faster than 180; a plane steeper
// than 0.7 is no ground unless the box started in it.
//
// ge:summary Quake II's collision set: the slide, the step everywhere, the ground a quarter under
// ge:keywords q2 q2-move collision slide clip-planes crease overbounce step-slide air-step
// ge:keywords find-ground collision-set q2_collision
// ge:skill shooter move
// ge:test tests/classic_q2_move_test.cpp
#include "brush/trace.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/slide_legs.hpp"

namespace ge::shooter {

namespace {

constexpr float kStepSize = 18;
constexpr float kOverbounce = 1.01f;
constexpr float kThrownAt = 180;
constexpr double kMinStepNormal = 0.7;

// Quake II's turning rule (slide_legs.hpp): a box that never leaves a solid loses its
// fall; distance made forgets the planes held; each plane held turns the velocity as the planes
// before left it, 1% off the plane.
struct Turning {
  static constexpr int kLegs = 4;
  HeldPlanes held;
  Vec3f set_out;

  bool traps(const CollideTrace& hit) const { return hit.all_solid; }
  void trapped(CollideBody& b) const {
    b.velocity.z = 0;
    b.blocked |= kCollideFloor | kCollideWall;
  }
  void moved() { held.forget(); }
  Turn turn(CollideBody& b, Vec3f normal) {
    if (held.full()) {
      b.velocity = {};
      return Turn::halt;
    }
    held.hold(normal);
    return turn_to_first_freeing(b, held, set_out, kOverbounce, true);
  }
  // A timed state leaves the slide with the velocity it came with.
  void finish(CollideBody& b) const {
    if (b.timed) b.velocity = set_out;
  }
};

void slide(CollideBody& b) {
  Turning rule;
  rule.set_out = b.velocity;
  slide_legs(b, rule);
}

// The slide; then from 18 up the slide again and 18 back down; the farther is kept.
void step_slide(CollideBody& b) {
  Vec3f& origin = b.origin;
  Vec3f& velocity = b.velocity;
  const Vec3f start_o = origin, start_v = velocity;
  slide(b);
  const int first = b.blocked;  // what the plain slide met is the move's answer
  const Vec3f down_o = origin, down_v = velocity;
  Vec3f up_at = start_o;
  up_at.z += kStepSize;
  if (b.sweep(up_at, up_at).all_solid) return;  // no room to step up
  origin = up_at;
  velocity = start_v;
  slide(b);
  b.blocked = first;
  Vec3f down = origin;
  down.z -= kStepSize;
  const CollideTrace t = b.sweep(origin, down);
  if (!t.all_solid) origin = t.end;
  const Vec3f stepped = origin;
  const float down_dist = (down_o.x - start_o.x) * (down_o.x - start_o.x) +
                          (down_o.y - start_o.y) * (down_o.y - start_o.y);
  const float up_dist = (stepped.x - start_o.x) * (stepped.x - start_o.x) +
                        (stepped.y - start_o.y) * (stepped.y - start_o.y);
  if (down_dist > up_dist || t.normal.z < kMinStepNormal) {
    origin = down_o;
    velocity = down_v;
    return;
  }
  velocity.z = down_v.z;
  b.stepped = true;
}

void move(CollideBody& b, CollideMedium medium, bool falling) {
  b.blocked = 0;
  b.stepped = false;
  if (falling) b.velocity.z -= b.fall;
  if (medium == CollideMedium::air && !(b.options & kCollideAirStep))
    slide(b);
  else
    step_slide(b);
}

void find_ground(CollideBody& b) {
  b.ground = CollideGround::none;
  b.ground_traced = false;
  if (b.velocity.z > kThrownAt) {
    b.found = CollideFound::thrown;
    return;
  }
  Vec3f below = b.origin;
  below.z = static_cast<float>(static_cast<double>(b.origin.z) - 0.25);
  const CollideTrace t = b.sweep(b.origin, below);
  b.ground_trace = t;
  b.ground_traced = true;
  if (t.entity < 0) {
    b.found = CollideFound::open;
  } else if (t.normal.z < kMinStepNormal && !t.start_solid) {
    b.found = CollideFound::steep;
  } else {
    b.found = CollideFound::walk;
    b.ground = CollideGround::walk;
  }
}

constexpr CollisionSet kSet{
    .id = "q2",
    .trace_rules = ge::brush::TraceRules::q2,
    .options = kCollideAirStep,
    .step = kStepSize,
    .reach = 0.25f,
    .move = &move,
    .find_ground = &find_ground,
};

}  // namespace

const CollisionSet& q2_collision() { return kSet; }

}  // namespace ge::shooter
