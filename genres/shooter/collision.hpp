// A GAME'S COLLISION LOGIC AS ONE SET. A player move has two halves: the BODY decides what the
// player wants (the wish, friction, acceleration, the jump, the water, the timers) and the
// COLLISION half carries the player's box through the world: the slide along the planes it meets,
// the step up a ledge, the ground under the feet, and how far short of a wall the box stops. Each
// classic game has its own collision half, and each is a `CollisionSet` (collision_sets.hpp): a
// table of two calls over one record (`CollideBody`) that any game's body fills. So a match can run
// one game's body over another game's collision (classic remix's `cr_physics`), and a game's own
// move is its body over its own set.
//
// WHAT A BODY DOES. Once a command it fills a `CollideBody` with its trace and touch callbacks.
// Before each call it writes the box's origin and velocity, the step's seconds, the speed gravity
// adds over the step (`fall`, its own product, so its own precision), whether a timed state holds
// the velocity (`timed`), and whether the player may be set down on the ground (`settle`). Then:
//   - `find_ground` answers what is under the feet (`found`, `ground`, `ground_trace`); the body
//     draws its own consequences (its flags, a landing's pause or animation, the touch);
//   - `move` carries the box for the step in a medium the body names (`CollideMedium`), with
//     `falling` when gravity acts through it; the set decides whether that is a plain slide or
//     one that climbs steps, and where gravity enters. The body reads back the origin, the
//     velocity and what was met (`blocked`, `floor_*`, `impact_speed`, `stepped`).
// A body that throws the player off the ground itself (a jump) sets `ground` to none.
//
// WHAT A SET IS HELD TO. A game's own move through its own set is that game's golden, bit for
// bit: a set's arithmetic is its game's, in 32-bit floats in the order written. The switches a
// server may set on a game's own collision (`kCollide*`) come from the body when the set is its
// own, and from the set's defaults (`options`) when another game's body runs it.
//
// THE TRACE'S RULES go with the set (`trace_rules`): on a map of brushes the server sets its
// tracer to them (`ge::brush::BrushTracer::set_rules`); a map of clip hulls has one way to trace.
//
// ge:summary A game's collision half as one set: slide, step, ground and trace rules any body runs
// ge:keywords collision collision-set collide-body slide step-slide find-ground ground-reach
// ge:keywords trace-rules margin overbounce medium falling timed settle blocked stepped cr_physics
// ge:keywords remix physics body-half collision-half seam
// ge:skill shooter move
// ge:test tests/classic_collision_sets_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooter/vec.hpp"

namespace ge::brush {
enum class TraceRules : uint8_t;
}

namespace ge::shooter {

// One trace's answer, as a body's world gives it. `entity` is the body's own number for what
// was hit, -1 when nothing was; the rest is the plane and the surface, for the bodies that read
// them off the ground.
struct CollideTrace {
  bool all_solid = false, start_solid = false;
  float fraction = 1;
  Vec3f end;
  Vec3f normal;
  int entity = -1;
  int32_t surface_flags = 0;
  int32_t contents = 0;
  float plane_dist = 0;
  uint8_t plane_type = 0, plane_signbits = 0;
};

// What the player has under the feet: nothing, a plane too steep to stand on (a set that slides
// along such a plane keeps it), or ground to walk on.
enum class CollideGround : uint8_t { none, steep, walk };

// What the last `find_ground` met. `thrown`: the player is leaving the ground too fast to be on
// it. `open`: nothing within reach. `stuck`: the box is in a solid and no place near it is free.
enum class CollideFound : uint8_t { unasked, thrown, open, steep, walk, stuck };

// Where a body moves the box. `launch` is a timed leap that gravity pulls on (out of water onto a
// bank); `rungs` a ladder.
enum class CollideMedium : uint8_t { ground, air, water, fly, rungs, launch };

// The planes a move's slide met (`CollideBody::blocked`).
inline constexpr int kCollideFloor = 1;  // one flat enough to stand on
inline constexpr int kCollideWall = 2;   // an upright one
inline constexpr int kCollideOther = 4;

// A set's switches. Each set reads its own and ignores the rest.
inline constexpr uint32_t kCollideAirStep = 1;   // in the air, a ledge is climbed as on the ground
inline constexpr uint32_t kCollideAirLedge = 2;  // in the air, a ledge after a wall, held to a step
                                                 // above the ground found below
inline constexpr uint32_t kCollideKeepGround =
    4;  // the ground persists: found by a slide, not asked
inline constexpr uint32_t kCollideSamePlane = 8;  // a plane met twice pushes the velocity off it (a
                                                  // trace that stops short can meet it again)
inline constexpr uint32_t kCollideFullStep = 16;  // a step rises a whole step or not at all (the
                                                  // raised box must stand free), and comes back
                                                  // down a whole step
inline constexpr uint32_t kCollideWalkWide = 32;  // the ground found walkable by its rise against
                                                  // 0.7 in double, not against the float 0.7

struct CollideBody {
  // The box: in and out.
  Vec3f origin, velocity;
  // In, the step's.
  float seconds = 0;
  float fall = 0;        // the speed gravity adds over the step
  bool timed = false;    // a timed state: a slide leaves the velocity as it set out
  bool settle = false;   // the player may be set down on the ground found
  uint32_t options = 0;  // kCollide*
  // The body's world.
  void* ctx = nullptr;
  CollideTrace (*trace)(void* ctx, Vec3f start, Vec3f end) = nullptr;
  // An entity met: by a slide, or (`ground`) as the ground. The body keeps what it counts.
  void (*touch)(void* ctx, int entity, bool ground) = nullptr;
  // The ground, as `find_ground` left it or the body cleared it.
  CollideGround ground = CollideGround::none;
  CollideFound found = CollideFound::unasked;
  bool ground_traced = false;  // `ground_trace` is the last find_ground's
  CollideTrace ground_trace;
  // Out, of the last move.
  int blocked = 0;        // kCollide* of the planes met; 0: the box got where it was going
  int floor_entity = -1;  // the last floor a slide met, and its plane
  Vec3f floor_normal;
  float impact_speed = 0;  // the hardest a slide ran into a plane (never reset by a set)
  bool stepped = false;    // the move kept a try from a step up

  CollideTrace sweep(Vec3f start, Vec3f end) const { return trace(ctx, start, end); }
  void met(int entity, bool as_ground = false) const {
    if (touch) touch(ctx, entity, as_ground);
  }
};

struct CollisionSet {
  std::string_view id;                // the game's: "q1", "q2", "q3"
  ge::brush::TraceRules trace_rules;  // how a map of brushes is traced under this set
  uint32_t options = 0;               // its switches when another game's body runs it
  float step = 18;                    // the highest ledge it climbs
  float reach = 0;                    // how far under the feet it looks for the ground
  void (*move)(CollideBody& b, CollideMedium medium, bool falling) = nullptr;
  void (*find_ground)(CollideBody& b) = nullptr;
};

// Which of `kCollide*` a plane is, by its normal's rise (a floor from 0.7 up, compared in double).
inline int collide_plane_kind(Vec3f normal) {
  if (static_cast<double>(normal.z) >= 0.7) return kCollideFloor;
  return normal.z == 0 ? kCollideWall : kCollideOther;
}

// THE WAY OUT OF A SOLID for a body that wears Quake's or Quake II's set and has none of its own.
// Those two trace rules stop a box 1/32 short of a wall, and a move ending less than that behind
// the wall's face is not stopped at all; each game's own body then moves out before its next step.
// Another's has to do so too, or the box stays a hair inside the wall and never moves again.
//
// Puts a box that stands in a solid at the nearest free place 1/16 of a unit round it, else 1/8:
// across the ground first, then up, then down. False: it is in a solid and none is free.
bool leave_solid(CollideBody& b);

}  // namespace ge::shooter
