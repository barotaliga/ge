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

#include "shooters_edge/q3/defs/q3_built.hpp"

#include "shooters_edge/q3/defs/q3_move.hpp"

#include <algorithm>
#include <bit>
#include <cstdlib>

#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "shooter/ladder.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move_step.hpp"

namespace ge::classic {
namespace sh = ge::shooter;

namespace detail::q3_move {
// Degrees to radians, as a float product of float pi.
constexpr float kRadians = 3.14159265358979323846f * 2 / 360;
static_assert(std::bit_cast<uint32_t>(kRadians) == 0x3C8EFA35u);

inline float sin_of(float radians) {
  return static_cast<float>(core::libm::sin(static_cast<double>(radians)));
}
inline float cos_of(float radians) {
  return static_cast<float>(core::libm::cos(static_cast<double>(radians)));
}

// A turn's sine and cosine, from degrees.
struct Turn {
  float sin, cos;
};
inline Turn turn_of(float degrees) {
  const float radians = degrees * kRadians;
  return {sin_of(radians), cos_of(radians)};
}

// The view's axes from its angles (pitch, yaw, roll in degrees): forward by the pitch and the
// yaw, then right and up rolled about it. The roll's products with the pitch's sine come first,
// which is the order the floats are held to.
inline void view_axes(const float angles[3], Vec3f& forward, Vec3f& right, Vec3f& up) {
  const Turn pitch = turn_of(angles[0]), yaw = turn_of(angles[1]), roll = turn_of(angles[2]);
  const float tipped = roll.sin * pitch.sin, lifted = roll.cos * pitch.sin;
  forward = {pitch.cos * yaw.cos, pitch.cos * yaw.sin, -pitch.sin};
  right = {roll.cos * yaw.sin - tipped * yaw.cos, -(tipped * yaw.sin) - roll.cos * yaw.cos,
           -(roll.sin * pitch.cos)};
  up = {lifted * yaw.cos + roll.sin * yaw.sin, lifted * yaw.sin - roll.sin * yaw.cos,
        roll.cos * pitch.cos};
}

inline float snap_whole(float v) {
  if (!(v > -8388608.0f && v < 8388608.0f)) return v;  // whole already (or not a number)
  const auto whole = static_cast<int32_t>(v);
  const float d = v - static_cast<float>(whole);
  int32_t r = whole;
  if (d > 0.5f || (d == 0.5f && (whole & 1)))
    ++r;
  else if (d < -0.5f || (d == -0.5f && (whole & 1)))
    --r;
  return static_cast<float>(r);
}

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

// A wish: the way the player wants to go, and how fast.
struct Wish {
  Vec3f dir;
  float speed = 0;
};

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
