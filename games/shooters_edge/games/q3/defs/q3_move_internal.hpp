// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// The body half of Quake III Arena's move, the parts its files share (q3_move.hpp,
// q3_move_step.hpp): the view's sines and turns, the snap to whole units, and the legs' and
// torso's animations started. Not part of the public API.
// Precision: every operation is a 32-bit float one in the order written, an integer in a float
// expression first made a float. A double enters in three places only, each result rounded to
// float at once: a square root (of a float), and the view's sines and cosines (of a float angle
// in radians, the degrees times a float 2 pi / 360).
//
// ge:summary Quake III Arena's move: the view's turns, the snap and the animations q3_move*.cpp
// ge:summary share
// ge:keywords q3 q3-move view-angles snap animations
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include "shooters_edge/games/q3/defs/q3_move.hpp"

#include <algorithm>
#include <bit>
#include <cstdlib>

#include "bsp/trace.hpp"
#include "gen3/body_move.hpp"
#include "shooter/ladder.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move_step.hpp"

namespace ge::classic {
namespace sh = ge::shooter;

namespace detail::q3_move {
// The view's axes and the snap to whole units: the kit's (gen3/body_move.hpp).
inline void view_axes(const float angles[3], Vec3f& forward, Vec3f& right, Vec3f& up) {
  const ge::shooter::ViewAxes a = ge::gen3::view_axes(angles);
  forward = a.forward;
  right = a.right;
  up = a.up;
}
using ge::gen3::snap_whole;

// The animations. A torso or legs animation restarts by flipping its toggle bit; the legs wait
// for their timer unless forced.
inline void start_torso(Q3PlayerState& ps, int32_t anim) {
  if (ps.move_type >= kQ3MoveDead) return;
  ps.torso_anim = ((ps.torso_anim & kQ3AnimToggle) ^ kQ3AnimToggle) | anim;
}
inline void start_legs(Q3PlayerState& ps, int32_t anim) {
  if (ps.move_type >= kQ3MoveDead) return;
  if (ps.legs_timer > 0) return;
  ps.legs_anim = ((ps.legs_anim & kQ3AnimToggle) ^ kQ3AnimToggle) | anim;
}
inline void continue_legs(Q3PlayerState& ps, int32_t anim) {
  if ((ps.legs_anim & ~kQ3AnimToggle) == anim) return;
  if (ps.legs_timer > 0) return;
  start_legs(ps, anim);
}
inline void continue_torso(Q3PlayerState& ps, int32_t anim) {
  if ((ps.torso_anim & ~kQ3AnimToggle) == anim) return;
  if (ps.torso_timer > 0) return;
  start_torso(ps, anim);
}
inline void force_legs(Q3PlayerState& ps, int32_t anim) {
  ps.legs_timer = 0;
  start_legs(ps, anim);
}

// A wish: the way the player wants to go, and how fast (the kit's).
using Wish = ge::gen3::MoveWish;

void friction(Q3Step& s);
void pull(Q3Step& s, const Wish& wish, float accel);
void water_jump_move(Q3Step& s);
void water_move(Q3Step& s);
void hold_still(Q3Step& s);
void fly_move(Q3Step& s);
void air_move(Q3Step& s);
void ladder_move(Q3Step& s);
void grapple_move(Q3Step& s);
void walk_move(Q3Step& s);
void dead_move(Q3Step& s);
void noclip_move(Q3Step& s);

}  // namespace detail::q3_move

}  // namespace ge::classic
