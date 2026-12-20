// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// A body's move (body_move.hpp): the view, friction, the wish and the pull, each a 32-bit float
// operation in the order written.
//
// ge:summary A body's move: the view's turn and axes, friction, the wish, the pull, the snap
// ge:keywords gen3 body-move friction accelerate view-axes snap
// ge:skill gen3 move
// ge:test tests/gen3_body_move_test.cpp
#include "gen3/body_move.hpp"

#include <algorithm>
#include <bit>
#include <cstdlib>

#include "core/libm/libm.hpp"
#include "shooter/collision_sets.hpp"

namespace ge::gen3 {

namespace sh = ge::shooter;

namespace {

// Degrees to radians, as a float product of float pi.
constexpr float kRadians = 3.14159265358979323846f * 2 / 360;
static_assert(std::bit_cast<uint32_t>(kRadians) == 0x3C8EFA35u);

struct Turn {
  float sin, cos;
};
Turn turn_of(float degrees) {
  const double radians = static_cast<double>(degrees * kRadians);
  return {static_cast<float>(core::libm::sin(radians)),
          static_cast<float>(core::libm::cos(radians))};
}

}  // namespace

ViewTurn view_turn(const int32_t cmd_angles[3], int32_t delta[3], int32_t steepest) {
  constexpr float kDegreesATurn = 360.0f / 65536;
  const auto wrapped = [&](int axis) {
    const uint32_t sum =
        static_cast<uint32_t>(cmd_angles[axis]) + static_cast<uint32_t>(delta[axis]);
    return static_cast<int32_t>(static_cast<int16_t>(sum));
  };
  ViewTurn v;
  const int32_t pitch = std::clamp(wrapped(0), -steepest, steepest);
  if (pitch != wrapped(0)) delta[0] = pitch - cmd_angles[0];
  v.angles[0] = static_cast<float>(pitch) * kDegreesATurn;
  v.angles[1] = static_cast<float>(wrapped(1)) * kDegreesATurn;
  v.angles[2] = static_cast<float>(wrapped(2)) * kDegreesATurn;
  return v;
}

// The roll's products with the pitch's sine come first, the order the floats are held to.
sh::ViewAxes view_axes(const float angles[3]) {
  const Turn pitch = turn_of(angles[0]), yaw = turn_of(angles[1]), roll = turn_of(angles[2]);
  const float tipped = roll.sin * pitch.sin, lifted = roll.cos * pitch.sin;
  sh::ViewAxes a;
  a.forward = {pitch.cos * yaw.cos, pitch.cos * yaw.sin, -pitch.sin};
  a.right = {roll.cos * yaw.sin - tipped * yaw.cos, -(tipped * yaw.sin) - roll.cos * yaw.cos,
             -(roll.sin * pitch.cos)};
  a.up = {lifted * yaw.cos + roll.sin * yaw.sin, lifted * yaw.sin - roll.sin * yaw.cos,
          roll.cos * pitch.cos};
  return a;
}

Vec3f apply_friction(Vec3f velocity, const Friction& f) {
  Vec3f vec = velocity;
  if (f.walking) vec.z = 0;
  const float speed = sh::length(vec);
  if (speed < 1) {
    velocity.x = 0;
    velocity.y = 0;
    if (f.stop_all) velocity.z = 0;
    return velocity;
  }
  float drop = 0;
  if (f.ground) {
    const float control = speed < f.stop_speed ? f.stop_speed : speed;
    drop += control * f.friction * f.seconds;
  }
  if (f.water_level)
    drop += speed * f.water_friction * static_cast<float>(f.water_level) * f.seconds;
  for (int i = 0; i < f.extra_count; ++i) drop += speed * f.extra[i] * f.seconds;
  float newspeed = speed - drop;
  if (newspeed < 0) newspeed = 0;
  newspeed /= speed;
  return velocity * newspeed;
}

MoveWish move_wish(Vec3f velocity) {
  MoveWish w{velocity};
  w.speed = sh::normalize(w.dir);
  return w;
}

float command_scale(int32_t speed, int32_t forward, int32_t right, int32_t up) {
  int32_t largest = 0, squares = 0;
  for (const int32_t part : {forward, right, up}) {
    largest = std::max(largest, std::abs(part));
    squares += part * part;
  }
  if (largest == 0) return 0;
  const float full = 127.0f * sh::root_of(static_cast<float>(squares));
  return static_cast<float>(speed) * static_cast<float>(largest) / full;
}

Vec3f flat_wish(Vec3f& forward, Vec3f& right, float fmove, float smove) {
  forward.z = 0;
  right.z = 0;
  sh::normalize(forward);
  sh::normalize(right);
  return {forward.x * fmove + right.x * smove, forward.y * fmove + right.y * smove, 0};
}

Vec3f ground_wish(Vec3f& forward, Vec3f& right, Vec3f normal, float overclip, float fmove,
                  float smove) {
  forward.z = 0;
  right.z = 0;
  forward = sh::q3_clip_velocity(forward, normal, overclip);
  right = sh::q3_clip_velocity(right, normal, overclip);
  sh::normalize(forward);
  sh::normalize(right);
  return {forward.x * fmove + right.x * smove, forward.y * fmove + right.y * smove,
          forward.z * fmove + right.z * smove};
}

Vec3f wish_3d(Vec3f forward, Vec3f right, float scale, float fmove, float smove, float umove) {
  Vec3f wish{scale * forward.x * fmove + scale * right.x * smove,
             scale * forward.y * fmove + scale * right.y * smove,
             scale * forward.z * fmove + scale * right.z * smove};
  wish.z += scale * umove;
  return wish;
}

float wade_scale(int32_t water_level, float swim_scale) {
  const float depth = static_cast<float>(water_level) / 3.0f;
  return 1.0f - (1.0f - swim_scale) * depth;
}

Vec3f pull(Vec3f velocity, const MoveWish& wish, float accel, float seconds) {
  const float room = wish.speed - sh::dot(velocity, wish.dir);
  if (room <= 0) return velocity;
  const float offered = accel * seconds * wish.speed;
  return velocity + wish.dir * (offered > room ? room : offered);
}

Vec3f air_pull(Vec3f velocity, const MoveWish& wish, float accel, float cap, float seconds) {
  if (cap <= 0 || wish.speed <= cap) return pull(velocity, wish, accel, seconds);
  const float room = cap - sh::dot(velocity, wish.dir);
  if (room <= 0) return velocity;
  float gain = accel * wish.speed * seconds;
  if (gain > room) gain = room;
  return sh::mad(velocity, gain, wish.dir);
}

Vec3f along_plane(Vec3f velocity, Vec3f normal, float overclip) {
  const float speed = sh::length(velocity);
  Vec3f v = sh::q3_clip_velocity(velocity, normal, overclip);
  sh::normalize(v);
  return v * speed;
}

Vec3f grip_pull(Vec3f velocity, const MoveWish& wish, float accel, float seconds, bool grounded,
                float grip) {
  const float room = wish.speed - sh::dot(velocity, wish.dir);
  if (room <= 0) return velocity;
  float gain = accel * seconds * wish.speed;
  if (gain > room) gain = room;
  if (grounded) {
    gain = static_cast<float>(static_cast<double>(gain) * (1.0 / static_cast<double>(grip)));
    if (gain > room) gain = room;
  }
  return velocity + wish.dir * gain;
}

SlopeTurn slope_keep(Vec3f velocity, Vec3f normal, float overclip, SlopeKeep keep) {
  const float speed = sh::length(velocity);
  Vec3f v = sh::q3_clip_velocity(velocity, normal, overclip);
  SlopeTurn out;
  if (keep == SlopeKeep::across && v.x == 0 && v.y == 0) {
    out.velocity = v;
    out.stopped = true;
    return out;
  }
  if (keep != SlopeKeep::ahead || sh::dot(v, velocity) > 0) {
    sh::normalize(v);
    v = v * speed;
  }
  out.velocity = v;
  out.stopped = keep == SlopeKeep::ahead && v.x == 0 && v.y == 0;
  return out;
}

int32_t move_way(int32_t was, int32_t right, int32_t forward) {
  // Rows by the side wish (left, none, right), columns by the forward one (back, none, ahead);
  // the middle is no wish at all.
  constexpr int32_t kNone = -1;
  constexpr int32_t kWay[3][3] = {{3, 2, 1}, {4, kNone, 0}, {5, 6, 7}};
  const auto sign = [](int32_t v) { return (v > 0) - (v < 0); };
  const int32_t wished = kWay[sign(right) + 1][sign(forward) + 1];
  if (wished != kNone) return wished;
  if (was == 2 || was == 6) return was + (was == 2 ? -1 : 1);
  return was;
}

Vec3f corpse_slow(Vec3f velocity, float slow) {
  float forward = sh::length(velocity);
  forward -= slow;
  if (forward <= 0) return {};
  sh::normalize(velocity);
  return velocity * forward;
}

float snap_whole(float v) {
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

}  // namespace ge::gen3
