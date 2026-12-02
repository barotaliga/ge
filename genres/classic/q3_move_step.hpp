// ONE STEP OF QUAKE III ARENA'S MOVE, as its two halves share it (q3_move.hpp). The BODY half
// (q3_move.cpp) decides what the player wants: the wish, friction, acceleration, the jump, the
// water, the timers, the weapon's clock and the animations. The COLLISION half (q3_collide.cpp)
// carries the box through the world: the slide along up to five planes, the step up and down,
// the ground under the feet and the way out of a solid. The halves meet here and nowhere else, so
// a match can run this body over another game's collision rules (and another game's body over
// these).
//
// ge:summary One step of Quake III Arena's move: the state its body and collision halves share
// ge:keywords q3 q3-move step body-half collision-half slide step-slide find-ground clip-velocity
// ge:keywords ground-plane walking impact-speed touch seam
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#pragma once

#include "classic/q3_move.hpp"

namespace ge::classic {

inline Vec3f q3_vec(const float a[3]) { return {a[0], a[1], a[2]}; }
inline void q3_put(float a[3], Vec3f v) {
  a[0] = v.x;
  a[1] = v.y;
  a[2] = v.z;
}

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
  Q3Trace ground{};           // the trace that found it
  float impact_speed = 0;     // the hardest a slide ran into a plane
  Vec3f previous_origin{}, previous_velocity{};
  int32_t previous_water_level = 0;

  // The player's box from `start` to `end`.
  Q3Trace trace(Vec3f start, Vec3f end) const {
    return world.trace(world.ctx, start, m.mins, m.maxs, end, ps.client, m.trace_mask);
  }
  void event(int32_t e) { q3_add_event(ps, e, 0); }
};

// THE COLLISION HALF (q3_collide.cpp).

// `in` slid off a plane: its part along `normal` taken out, times `overbounce` when it runs into
// the plane and divided by it when it leaves, so the result always points a little off the plane.
Vec3f q3_clip_velocity(Vec3f in, Vec3f normal, float overbounce);
// Moves the box by its velocity for the step, sliding along what it hits; with `gravity` the
// velocity falls through the step (the move made at the mean of the two ends). True when
// anything was hit.
bool q3_slide(Q3Step& s, bool gravity);
// The slide, then where it was stopped a second try from a step higher, pushed back down.
void q3_step_slide(Q3Step& s, bool gravity);
// The ground a quarter unit under the box: sets `walking`, `ground_plane`, `ground` and the
// state's ground entity, and lands a falling player.
void q3_find_ground(Q3Step& s);
// Notes an entity touched, once; never the world.
void q3_touch(Q3Move& m, int32_t entity);

// THE BODY HALF's pieces the collision half calls (q3_move.cpp).

// The legs' jump animation, forwards or backwards by the forward wish.
void q3_jump_animation(Q3Step& s);
// A landing: its animation, and the event its speed earns.
void q3_crash_land(Q3Step& s);

}  // namespace ge::classic
