// ONE STEP OF QUAKE III ARENA'S MOVE, as its body shares it. The BODY (q3_move.cpp) decides what
// the player wants: the wish, friction, acceleration, the jump, the water, the timers, the
// weapon's clock and the animations. The COLLISION half carries the box through the world: the
// slide, the step up and down, the ground under the feet and the way out of a solid. It is a
// collision set (shooter/collision.hpp), the game's own (shooter/collide_q3.cpp) unless the move
// was handed another game's (`Q3Move::collision`), and the body meets it at two calls
// (q3_move_carry.cpp): `q3_carry` and `q3_find_ground`.
//
// ge:summary One step of Quake III Arena's move: the state its body and collision halves share
// ge:keywords q3 q3-move step body-half collision-half slide step-slide find-ground clip-velocity
// ge:keywords ground-plane walking impact-speed touch seam q3_carry collision-set
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace ge::classic {

struct Q3Step {
  Q3PlayerState& ps;
  Q3Move& m;
  const Q3World& world;
  // The step's own, zero at its start.
  Vec3f forward{}, right{}, up{};  // the view's axes
  float seconds = 0;
  int32_t msec = 0;
  bool walking = false;       // on ground flat enough to stand on
  bool ground_plane = false;  // a plane under the feet, walkable or not
  bool ladder = false;        // a ladder just ahead: the body climbs
  Q3Trace ground{};           // the trace that found it
  float impact_speed = 0;     // the hardest a slide ran into a plane
  Vec3f previous_origin{}, previous_velocity{};
  int32_t previous_water_level = 0;
  ge::shooter::CollideBody body{};  // the box as the collision set sees it (q3_move_carry.cpp)

  // The player's box from `start` to `end`.
  Q3Trace trace(Vec3f start, Vec3f end) const {
    return world.trace(world.ctx, start, m.mins, m.maxs, end, ps.client, m.trace_mask);
  }
  void event(int32_t e) { q3_add_event(ps, e, 0); }
};

// THE BODY'S TWO CALLS ON ITS COLLISION SET (q3_move_carry.cpp).

// Carries the box by its velocity for the step through `medium`, with `falling` when gravity
// acts through it: the state's origin and velocity moved, what was touched noted, and a step
// climbed raising the event its height earns (the view smooths it).
void q3_carry(Q3Step& s, ge::shooter::CollideMedium medium, bool falling);
// The ground under the box: sets `walking`, `ground_plane`, `ground` and the state's ground
// entity; a player who walks off an edge or is thrown off the ground goes into the jump
// animation, solid ground ends a water jump, and a falling player lands.
void q3_find_ground(Q3Step& s);
// Notes an entity touched, once; never the world.
void q3_touch(Q3Move& m, int32_t entity);

// A velocity turned along a plane, as the game's collision set turns it.
using ge::shooter::q3_clip_velocity;

// THE BODY's pieces its ground check calls (q3_move.cpp).

// The legs' jump animation, forwards or backwards by the forward wish.
void q3_jump_animation(Q3Step& s);
// A landing: its animation, and the event its speed earns.
void q3_crash_land(Q3Step& s);

}  // namespace ge::classic
