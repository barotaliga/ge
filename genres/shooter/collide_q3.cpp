// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// QUAKE III ARENA'S COLLISION, as a set any game's body runs (collision.hpp): the slide,
// the step, the ground. Precision: every operation is a 32-bit float one in the order written; a
// length's square root is taken in double and rounded to float (vec.hpp).
//
// The slide. Up to four tries, each a trace along what is left of the step. A try that ends in
// the open is the whole move. A hit takes its share of the time and adds its plane to the planes
// the move may not turn into (the ground plane and the starting direction are there from the
// start; five at most, a sixth stops the player). A plane already held, hit again, is not added:
// the velocity is pushed off it by the plane's own normal, which frees a box caught by rounding
// on a slanted plane. Then the velocity is made to run along every plane held: the first plane
// it enters (a dot under 0.1) clips it; if the clipped velocity enters a second, it is clipped
// to that too, and if that sends it back into the first, it runs along the crease the two make;
// a third plane entered then stops the player dead. With gravity the move is made at the mean of
// the velocity's two ends and ends at the falling one.
//
// The step. Only where the slide met something, and while still rising only off ground that is
// within a step below and flat enough: up as far as there is room (18 at most), the slide again
// from there, back down by as much as it rose, the velocity turned along what it lands on.
// Under water the box only slides. Under `kCollideFullStep` the step rises a whole step or not
// at all: the raised box must stand free where it is put, and it comes back down a whole step.
// Under `kCollideWalkWide` the walkable compare (the rising step's ground, the ground found) is
// made against 0.7 in double.
//
// The ground. A quarter unit under the box. A box in a solid looks for a free place a unit
// round it. A player rising at more than 10 off the plane is thrown off it; a plane steeper than
// 0.7 is kept to slide along but is nothing to stand on.
//
// ge:summary Quake III Arena's collision set: the slide, the step up, the ground check
// ge:keywords q3 q3-move collision slide clip-planes crease overclip step-slide step-events
// ge:keywords find-ground all-solid jitter steep kick-off collision-set q3_collision full-step
// ge:skill shooter move
// ge:test tests/classic_q3_move_test.cpp
#include "brush/trace.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/slide_legs.hpp"

namespace ge::shooter {

namespace {

constexpr float kOverclip = 1.001f;  // a turned velocity leaves the plane by this
constexpr float kStep = 18;
constexpr float kMinWalk = 0.7f;  // a ground plane's z below this is too steep to stand on

constexpr float kLeaves = 0.1f;  // a velocity this far off a plane no longer enters it
constexpr float kReach = 0.25f;

// The box is in a solid where it stands: tries the 27 places a unit round it, and when one is
// free takes the ground from where it stands after all. False: nowhere is free.
bool free_place_near(CollideBody& b, CollideTrace& tr) {
  const Vec3f org = b.origin;
  for (int i = -1; i <= 1; ++i)
    for (int j = -1; j <= 1; ++j)
      for (int k = -1; k <= 1; ++k) {
        Vec3f point = org;
        point.x += static_cast<float>(i);
        point.y += static_cast<float>(j);
        point.z += static_cast<float>(k);
        tr = b.sweep(point, point);
        if (!tr.all_solid) {
          point = {org.x, org.y, org.z - kReach};
          tr = b.sweep(org, point);
          b.ground_trace = tr;
          return true;
        }
      }
  return false;
}

// A velocity and the one the step ends on under gravity, turned together.
struct Course {
  Vec3f now, end;
  Course along(Vec3f plane) const {
    return {q3_clip_velocity(now, plane, kOverclip), q3_clip_velocity(end, plane, kOverclip)};
  }
};

// True when the ground found under the body, rising by `rise`, is too steep to stand on: against
// the float 0.7, or under `kCollideWalkWide` against 0.7 in double.
bool too_steep(const CollideBody& b, float rise) {
  if (b.options & kCollideWalkWide) return static_cast<double>(rise) < 0.7;
  return rise < kMinWalk;
}

// True when `v` runs clear of `plane` (a tenth or more off it).
bool leaves(Vec3f v, Vec3f plane) { return dot(v, plane) >= kLeaves; }

// Quake III Arena's turning rule (slide_legs.hpp). The planes held are never forgotten
// within a slide, and they start with the ground under the feet and the way the move set out. A
// plane held already, met again, pushes the velocity off itself by its normal. Otherwise the first
// plane held that the velocity enters turns it, and then every other plane the turned velocity
// still enters turns it again; when that sends it back into the first, it runs along the crease
// of the two, and a third plane in the crease's way stops the player dead.
struct Turning {
  static constexpr int kLegs = 4;
  HeldPlanes held;
  Vec3f set_out;      // what a timed state leaves the slide with
  Vec3f falling_end;  // the velocity at the step's end, turned as the running one is
  bool falling = false;

  // The move as it sets out: under gravity it is made at the mean of the velocity's two ends,
  // pressed along the ground the player holds.
  Turning(CollideBody& b, bool gravity)
      : set_out(b.velocity), falling_end(b.velocity), falling(gravity) {
    const bool on_plane = b.ground != CollideGround::none;
    const Vec3f ground = b.ground_trace.normal;
    if (falling) {
      falling_end.z -= b.fall;
      b.velocity.z = (b.velocity.z + falling_end.z) * 0.5f;
      set_out.z = falling_end.z;
      if (on_plane) b.velocity = q3_clip_velocity(b.velocity, ground, kOverclip);
    }
    if (on_plane) held.hold(ground);
    Vec3f heading = b.velocity;
    normalize(heading);
    held.hold(heading);
  }

  bool traps(const CollideTrace& hit) const { return hit.all_solid; }
  // No fall builds up in a solid; sideways may still free the box.
  void trapped(CollideBody& b) const {
    b.velocity.z = 0;
    b.blocked |= kCollideFloor | kCollideWall;
  }
  void moved() {}

  Turn turn(CollideBody& b, Vec3f normal) {
    if (held.full()) return stop(b);
    if (held.faces(normal)) {
      b.velocity = normal + b.velocity;
      return Turn::on;
    }
    held.hold(normal);

    int first = 0;
    while (first < held.count && leaves(b.velocity, held.at[first])) ++first;
    if (first == held.count) return Turn::on;
    const Vec3f entered = held.at[first];
    const float into = -dot(b.velocity, entered);
    if (into > b.impact_speed) b.impact_speed = into;

    Course course = Course{b.velocity, falling_end}.along(entered);
    for (int other = 0; other < held.count; ++other) {
      if (other == first || leaves(course.now, held.at[other])) continue;
      course = course.along(held.at[other]);
      if (dot(course.now, entered) >= 0) continue;
      Vec3f crease = cross(entered, held.at[other]);
      normalize(crease);
      course.now = crease * dot(crease, b.velocity);
      course.end = crease * dot(crease, falling_end);
      if (crease_blocked(course.now, first, other)) return stop(b);
    }
    b.velocity = course.now;
    falling_end = course.end;
    return Turn::on;
  }

  void finish(CollideBody& b) const {
    if (falling) b.velocity = falling_end;
    // A timed state (a water jump, a landing, a knock back) keeps the velocity it set out with.
    if (b.timed) b.velocity = set_out;
  }

 private:
  static Turn stop(CollideBody& b) {
    b.velocity = {};
    return Turn::dead;
  }
  // A plane held, other than the crease's two, that a velocity along the crease enters.
  bool crease_blocked(Vec3f along, int one, int two) const {
    for (int k = 0; k < held.count; ++k)
      if (k != one && k != two && !leaves(along, held.at[k])) return true;
    return false;
  }
};

// True when anything was met.
bool slide(CollideBody& b, bool gravity) {
  Turning rule(b, gravity);
  b.blocked = 0;
  slide_legs(b, rule);
  return b.blocked != 0;
}

void step_slide(CollideBody& b, bool gravity) {
  const Vec3f start_o = b.origin;
  const Vec3f start_v = b.velocity;
  if (!slide(b, gravity)) return;  // it got where it was going
  const int first = b.blocked;     // what the plain slide met is the move's answer

  Vec3f down = start_o;
  down.z -= kStep;
  CollideTrace tr = b.sweep(start_o, down);
  // Still rising: step only off ground that is near and flat enough, its rise held against 0.7
  // in double (a rise of exactly the float 0.7 is too steep here, in every game of the set).
  const Vec3f straight_up{0, 0, 1};
  if (b.velocity.z > 0 &&
      (tr.fraction == 1.0f || static_cast<double>(dot(tr.normal, straight_up)) < 0.7))
    return;

  Vec3f up = start_o;
  up.z += kStep;
  float step_size = kStep;
  if (b.options & kCollideFullStep) {
    tr = b.sweep(up, up);
    if (tr.all_solid) return;  // the raised box is not free
    b.origin = up;
  } else {
    tr = b.sweep(start_o, up);
    if (tr.all_solid) return;  // no room to step up
    step_size = tr.end.z - start_o.z;
    b.origin = tr.end;
  }
  b.velocity = start_v;
  slide(b, gravity);
  b.blocked = first;

  // Back down by as much as it rose.
  const Vec3f top = b.origin;
  down = top;
  down.z -= step_size;
  tr = b.sweep(top, down);
  if (!tr.all_solid) b.origin = tr.end;
  if (tr.fraction < 1.0f) b.velocity = q3_clip_velocity(b.velocity, tr.normal, kOverclip);
  b.stepped = true;
}

void move(CollideBody& b, CollideMedium medium, bool falling) {
  b.blocked = 0;
  b.stepped = false;
  if (medium == CollideMedium::water)
    slide(b, falling);
  else
    step_slide(b, falling);
}

void find_ground(CollideBody& b) {
  const Vec3f org = b.origin;
  const Vec3f point{org.x, org.y, org.z - kReach};
  CollideTrace tr = b.sweep(org, point);
  b.ground_trace = tr;
  b.ground_traced = true;
  b.ground = CollideGround::none;

  if (tr.all_solid && !free_place_near(b, tr)) {
    b.found = CollideFound::stuck;
    return;
  }
  if (tr.fraction == 1.0f) {
    b.found = CollideFound::open;
    return;
  }
  if (b.velocity.z > 0 && dot(b.velocity, tr.normal) > 10) {
    b.found = CollideFound::thrown;
    return;
  }
  if (too_steep(b, tr.normal.z)) {
    b.found = CollideFound::steep;
    b.ground = CollideGround::steep;
    return;
  }
  b.found = CollideFound::walk;
  b.ground = CollideGround::walk;
}

constexpr CollisionSet kSet{
    .id = "q3",
    .trace_rules = ge::brush::TraceRules::q3,
    .options = 0,
    .step = kStep,
    .reach = kReach,
    .move = &move,
    .find_ground = &find_ground,
};

}  // namespace

Vec3f q3_clip_velocity(Vec3f in, Vec3f normal, float overbounce) {
  float backoff = dot(in, normal);
  if (backoff < 0)
    backoff *= overbounce;
  else
    backoff /= overbounce;
  return {in.x - normal.x * backoff, in.y - normal.y * backoff, in.z - normal.z * backoff};
}

const CollisionSet& q3_collision() { return kSet; }

}  // namespace ge::shooter
