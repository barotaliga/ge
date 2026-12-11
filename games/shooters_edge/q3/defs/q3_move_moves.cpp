// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// The body half of Quake III Arena's move, the moves (q3_move.hpp, q3_move_step.hpp): friction,
// the wish and the pull toward it on the ground and in the air, jumps and water jumps, and the
// water, flight, air, ladder, grapple, walk, dead and noclip moves.
// Precision: every operation is a 32-bit float one in the order written, an integer in a float
// expression first made a float. A double enters in three places only, each result rounded to
// float at once: a square root (of a float), and the view's sines and cosines (of a float angle
// in radians, the degrees times a float 2 pi / 360).
//
// ge:summary Quake III Arena's move: friction, accelerate, jumps and each move type
// ge:keywords q3 q3-move friction accelerate air-move walk-move water-move fly-move noclip
// ge:keywords grapple jump water-jump ladder
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#include "shooters_edge/q3/defs/q3_move_internal.hpp"

namespace ge::classic {

using namespace detail::q3_move;

namespace detail::q3_move {

// Ground, water and flight friction on the velocity: on the ground a speed under 100 slows as
// if it were 100, so a player stops.
void friction(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  Vec3f vec = q3_vec(ps.velocity);
  if (s.walking) vec.z = 0;  // a slope's rise is no speed
  const float speed = sh::length(vec);
  if (speed < 1) {
    ps.velocity[0] = 0;
    ps.velocity[1] = 0;  // the fall stays: a still swimmer sinks
    return;
  }
  float drop = 0;
  if (s.m.water_level <= 1 && s.walking && !(s.ground.surface_flags & kQ3SurfSlick) &&
      !(ps.move_flags & kQ3MfTimeKnockback)) {
    const Q3Feel& feel = s.m.feel;
    const float control = speed < feel.stop_speed ? feel.stop_speed : speed;
    drop += control * feel.friction * s.seconds;
  }
  if (s.m.water_level)
    drop += speed * s.m.feel.water_friction * static_cast<float>(s.m.water_level) * s.seconds;
  if (ps.powerups[kQ3PowerFlight]) drop += speed * kQ3FlightFriction * s.seconds;
  if (ps.move_type == kQ3MoveSpectator) drop += speed * kQ3SpectatorFriction * s.seconds;

  float newspeed = speed - drop;
  if (newspeed < 0) newspeed = 0;
  newspeed /= speed;
  ps.velocity[0] = ps.velocity[0] * newspeed;
  ps.velocity[1] = ps.velocity[1] * newspeed;
  ps.velocity[2] = ps.velocity[2] * newspeed;
}

Wish wish_of(Vec3f velocity) {
  Wish w{velocity};
  w.speed = sh::normalize(w.dir);
  return w;
}

// The wish's pull: speed is added along the wish's direction until the velocity's part along it
// reaches the wish speed. Only that part is measured, so a wish held to the side of a fast
// velocity keeps adding: the strafe jump.
void pull(Q3Step& s, const Wish& wish, float accel) {
  float* const velocity = s.ps.velocity;
  const float room = wish.speed - sh::dot(q3_vec(velocity), wish.dir);
  if (room <= 0) return;
  const float offered = accel * s.seconds * wish.speed;
  const Vec3f gain = wish.dir * (offered > room ? room : offered);
  for (int axis = 0; axis < 3; ++axis) velocity[axis] += gain[axis];
}

// The air's pull, by the feel: its own rate, and under a feel that holds the wish (`air_wish_cap`)
// the gain measured against the held wish while the rate still takes the whole one, so a wish
// held to the side of the velocity keeps adding however fast the player goes.
void air_pull(Q3Step& s, const Wish& wish) {
  const Q3Feel& feel = s.m.feel;
  if (feel.air_wish_cap <= 0 || wish.speed <= feel.air_wish_cap) {
    pull(s, wish, feel.air_accelerate);
    return;
  }
  Q3PlayerState& ps = s.ps;
  const float room = feel.air_wish_cap - sh::dot(q3_vec(ps.velocity), wish.dir);
  if (room <= 0) return;
  float gain = feel.air_accelerate * wish.speed * s.seconds;
  if (gain > room) gain = room;
  q3_put(ps.velocity, sh::mad(q3_vec(ps.velocity), gain, wish.dir));
}

// What a command's three wishes are worth in speed: the state's speed at full deflection of the
// largest, whatever the others are, so a diagonal runs no faster.
float command_scale(const Q3PlayerState& ps, const Q3Command& cmd) {
  int largest = 0, squares = 0;
  const int wishes[] = {static_cast<int>(cmd.forward_move), static_cast<int>(cmd.right_move),
                        static_cast<int>(cmd.up_move)};
  for (const int part : wishes) {
    largest = std::max(largest, std::abs(part));
    squares += part * part;
  }
  if (largest == 0) return 0;
  const float full = 127.0f * sh::root_of(static_cast<float>(squares));
  return static_cast<float>(ps.speed) * static_cast<float>(largest) / full;
}

// Which of eight ways the wish runs against the view, for the legs' turn: counted from straight
// ahead round by the left. Rows by the side wish (left, none, right), columns by the forward one
// (back, none, ahead); the middle is no wish at all.
constexpr int32_t kNoWay = -1;
constexpr int32_t kWay[3][3] = {{3, 2, 1}, {4, kNoWay, 0}, {5, 6, 7}};

void set_movement_dir(Q3Step& s) {
  const auto sign = [](int v) { return (v > 0) - (v < 0); };
  int32_t& way = s.ps.movement_dir;
  const int32_t wished = kWay[sign(s.m.cmd.right_move) + 1][sign(s.m.cmd.forward_move) + 1];
  if (wished != kNoWay)
    way = wished;
  else if (way == 2 || way == 6)
    way += way == 2 ? -1 : 1;  // still after a sidestep: the nearest diagonal ahead
}

// The jump: 270 up, once a press. A press held from before is no jump, and its up wish is
// dropped so it does not slow the run.
bool check_jump(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  if (ps.move_flags & kQ3MfRespawned) return false;  // not until every button is up
  if (s.m.cmd.up_move < 10) return false;
  // Held since the last jump, or (a feel with a landing pause) the pause still running: no
  // jump, and the up wish dropped so it does not slow the run.
  const bool pausing = s.m.feel.land_pause_ms > 0 && (ps.move_flags & kQ3MfTimeLand) != 0;
  if ((ps.move_flags & kQ3MfJumpHeld) || pausing) {
    s.m.cmd.up_move = 0;
    return false;
  }
  s.ground_plane = false;
  s.walking = false;
  ps.move_flags |= kQ3MfJumpHeld;
  ps.ground_entity = kQ3EntityNone;
  const float rise = ps.velocity[2] + kQ3JumpVelocity;
  ps.velocity[2] = s.m.feel.jump_adds && rise > kQ3JumpVelocity ? rise : kQ3JumpVelocity;
  s.event(kQ3EvJump);
  q3_jump_animation(s);
  return true;
}

// The jump out of water onto a bank: at waist depth, solid 30 units ahead at 4 up and open air
// 16 above that.
bool check_water_jump(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  if (ps.move_time) return false;
  if (s.m.water_level != 2) return false;
  Vec3f flat{s.forward.x, s.forward.y, 0};
  sh::normalize(flat);
  Vec3f spot = sh::mad(q3_vec(ps.origin), 30, flat);
  spot.z += 4;
  int32_t cont = s.world.contents(s.world.ctx, spot, ps.client);
  if (!(cont & kQ3Solid)) return false;
  spot.z += 16;
  cont = s.world.contents(s.world.ctx, spot, ps.client);
  if (cont) return false;
  q3_put(ps.velocity, s.forward * 200.0f);
  ps.velocity[2] = s.m.feel.water_jump;
  ps.move_flags |= kQ3MfTimeWaterJump;
  ps.move_time = 2000;
  return true;
}

// A water jump under way: no control, it falls, and it ends when it starts down.
void water_jump_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  q3_carry(s, sh::CollideMedium::launch, true);
  ps.velocity[2] -= static_cast<float>(ps.gravity) * s.seconds;
  if (ps.velocity[2] < 0) {
    ps.move_flags &= ~kQ3MfAllTimes;
    ps.move_time = 0;
  }
}

// The wish in three dimensions (swimming, flying): the view's forward and right by the command,
// and the up wish straight up.
Vec3f wish_3d(const Q3Step& s, float scale) {
  const auto f = static_cast<float>(s.m.cmd.forward_move);
  const auto r = static_cast<float>(s.m.cmd.right_move);
  Vec3f wish{scale * s.forward.x * f + scale * s.right.x * r,
             scale * s.forward.y * f + scale * s.right.y * r,
             scale * s.forward.z * f + scale * s.right.z * r};
  wish.z += scale * static_cast<float>(s.m.cmd.up_move);
  return wish;
}

void water_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  if (check_water_jump(s)) {
    water_jump_move(s);
    return;
  }
  friction(s);
  const float scale = command_scale(ps, s.m.cmd);
  Vec3f wishvel;
  if (scale == 0)
    wishvel = {0, 0, -60};  // no wish: sink
  else
    wishvel = wish_3d(s, scale);
  Wish wish = wish_of(wishvel);
  if (wish.speed > static_cast<float>(ps.speed) * s.m.feel.swim_scale)
    wish.speed = static_cast<float>(ps.speed) * s.m.feel.swim_scale;
  pull(s, wish, s.m.feel.water_accelerate);

  // Up a slope under water at the speed it had.
  if (s.ground_plane && sh::dot(q3_vec(ps.velocity), s.ground.normal) < 0) {
    const float vel = sh::length(q3_vec(ps.velocity));
    Vec3f v = q3_clip_velocity(q3_vec(ps.velocity), s.ground.normal, kQ3Overclip);
    sh::normalize(v);
    q3_put(ps.velocity, v * vel);
  }
  q3_carry(s, sh::CollideMedium::water, false);
}

// The invulnerability sphere: the wish is dropped and the player stands where he is.
void hold_still(Q3Step& s) {
  s.m.cmd.forward_move = s.m.cmd.right_move = s.m.cmd.up_move = 0;
  std::ranges::fill(s.ps.velocity, 0.0f);
}

// Flight (the power, and a spectator): friction, the wish in three dimensions, no gravity.
void fly_move(Q3Step& s) {
  friction(s);
  const float scale = command_scale(s.ps, s.m.cmd);
  Vec3f wishvel;
  if (scale != 0) wishvel = wish_3d(s, scale);
  pull(s, wish_of(wishvel), kQ3FlyAccelerate);
  q3_carry(s, sh::CollideMedium::fly, false);
}

void air_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  friction(s);
  const auto fmove = static_cast<float>(s.m.cmd.forward_move);
  const auto smove = static_cast<float>(s.m.cmd.right_move);
  const float scale = command_scale(ps, s.m.cmd);
  set_movement_dir(s);

  // The wish lies flat.
  s.forward.z = 0;
  s.right.z = 0;
  sh::normalize(s.forward);
  sh::normalize(s.right);
  const Vec3f wishvel{s.forward.x * fmove + s.right.x * smove,
                      s.forward.y * fmove + s.right.y * smove, 0};
  Wish wish = wish_of(wishvel);
  wish.speed *= scale;
  air_pull(s, wish);

  // A plane too steep to stand on is still slid along.
  if (s.ground_plane)
    q3_put(ps.velocity, q3_clip_velocity(q3_vec(ps.velocity), s.ground.normal, kQ3Overclip));
  q3_carry(s, sh::CollideMedium::air, true);
}

// On a ladder (shooter/ladder.hpp): the ground's friction as if standing, the level wish held to
// the rungs, climbing by the view or the up move, gravity holding still when neither asks.
void ladder_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  const float speed = sh::length(q3_vec(ps.velocity));
  if (speed < 1) {
    ps.velocity[0] = 0;
    ps.velocity[1] = 0;
  } else {
    const Q3Feel& feel = s.m.feel;
    const float control = speed < feel.stop_speed ? feel.stop_speed : speed;
    float newspeed = speed - control * feel.friction * s.seconds;
    if (newspeed < 0) newspeed = 0;
    newspeed /= speed;
    for (float& part : ps.velocity) part *= newspeed;
  }
  const Q3Command& cmd = s.m.cmd;
  const float scale = command_scale(ps, cmd);
  Vec3f ahead{s.forward.x, s.forward.y, 0}, side{s.right.x, s.right.y, 0};
  sh::normalize(ahead);
  sh::normalize(side);
  const auto fmove = static_cast<float>(cmd.forward_move);
  const auto smove = static_cast<float>(cmd.right_move);
  Vec3f wish{(ahead.x * fmove + side.x * smove) * scale, (ahead.y * fmove + side.y * smove) * scale,
             0};
  sh::ladder_wish(wish, ps.velocity[2], ps.view_angles[0], cmd.forward_move, cmd.up_move);
  pull(s, wish_of(wish), s.m.feel.accelerate);
  if (wish.z == 0) {
    Vec3f v = q3_vec(ps.velocity);
    sh::ladder_hold(v, static_cast<float>(ps.gravity), s.seconds);
    q3_put(ps.velocity, v);
  }
  q3_carry(s, sh::CollideMedium::rungs, false);
}

// The grapple's pull: toward the hook, 16 short of it along the view, at 800 (slower within 100).
void grapple_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  Vec3f v = s.forward * -16.0f;
  v = q3_vec(ps.grapple_point) + v;
  Vec3f vel = v - q3_vec(ps.origin);
  const float vlen = sh::length(vel);
  sh::normalize(vel);
  if (vlen <= 100)
    vel = vel * (10 * vlen);
  else
    vel = vel * 800.0f;
  q3_put(ps.velocity, vel);
  s.ground_plane = false;
}

void walk_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  if (s.m.water_level > 2 && sh::dot(s.forward, s.ground.normal) > 0) {
    water_move(s);  // under water and looking away from the ground: swim
    return;
  }
  if (check_jump(s)) {
    if (s.m.water_level > 1)
      water_move(s);
    else
      air_move(s);
    return;
  }

  friction(s);
  const auto fmove = static_cast<float>(s.m.cmd.forward_move);
  const auto smove = static_cast<float>(s.m.cmd.right_move);
  const float scale = command_scale(ps, s.m.cmd);
  set_movement_dir(s);

  // The wish lies on the ground plane, so a slope is run at full speed.
  s.forward.z = 0;
  s.right.z = 0;
  s.forward = q3_clip_velocity(s.forward, s.ground.normal, kQ3Overclip);
  s.right = q3_clip_velocity(s.right, s.ground.normal, kQ3Overclip);
  sh::normalize(s.forward);
  sh::normalize(s.right);
  const Vec3f wishvel{s.forward.x * fmove + s.right.x * smove,
                      s.forward.y * fmove + s.right.y * smove,
                      s.forward.z * fmove + s.right.z * smove};
  Wish wish = wish_of(wishvel);
  wish.speed *= scale;

  if (ps.move_flags & kQ3MfDucked) {
    if (wish.speed > static_cast<float>(ps.speed) * kQ3DuckScale)
      wish.speed = static_cast<float>(ps.speed) * kQ3DuckScale;
  }
  // Wading: slower by the depth, down to the swimmer's share at the eyes.
  if (s.m.water_level) {
    float water_scale = static_cast<float>(s.m.water_level) / 3.0f;
    water_scale = 1.0f - (1.0f - s.m.feel.swim_scale) * water_scale;
    if (wish.speed > static_cast<float>(ps.speed) * water_scale)
      wish.speed = static_cast<float>(ps.speed) * water_scale;
  }

  // On a slick surface, or just knocked back, the ground holds no better than the air.
  const bool loose =
      (s.ground.surface_flags & kQ3SurfSlick) || (ps.move_flags & kQ3MfTimeKnockback);
  pull(s, wish, loose ? kQ3AirAccelerate : s.m.feel.accelerate);
  if (loose) ps.velocity[2] -= static_cast<float>(ps.gravity) * s.seconds;

  // Along the ground plane at the speed it had, so a slope neither slows nor speeds it.
  const float vel = sh::length(q3_vec(ps.velocity));
  Vec3f v = q3_clip_velocity(q3_vec(ps.velocity), s.ground.normal, kQ3Overclip);
  sh::normalize(v);
  q3_put(ps.velocity, v * vel);

  if (ps.velocity[0] == 0 && ps.velocity[1] == 0) return;  // standing still
  q3_carry(s, sh::CollideMedium::ground, false);
}

// A corpse on the ground slows by 20 a step.
void dead_move(Q3Step& s) {
  if (!s.walking) return;
  Q3PlayerState& ps = s.ps;
  float forward = sh::length(q3_vec(ps.velocity));
  forward -= 20;
  if (forward <= 0) {
    q3_put(ps.velocity, {});
  } else {
    Vec3f v = q3_vec(ps.velocity);
    sh::normalize(v);
    q3_put(ps.velocity, v * forward);
  }
}

void noclip_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  ps.view_height = kQ3ViewStand;

  const float speed = sh::length(q3_vec(ps.velocity));
  if (speed < 1) {
    q3_put(ps.velocity, {});
  } else {
    float drop = 0;
    const float fric = kQ3Friction * 1.5f;
    const float control = speed < kQ3StopSpeed ? kQ3StopSpeed : speed;
    drop += control * fric * s.seconds;
    float newspeed = speed - drop;
    if (newspeed < 0) newspeed = 0;
    newspeed /= speed;
    q3_put(ps.velocity, q3_vec(ps.velocity) * newspeed);
  }

  const float scale = command_scale(ps, s.m.cmd);
  const auto fmove = static_cast<float>(s.m.cmd.forward_move);
  const auto smove = static_cast<float>(s.m.cmd.right_move);
  Vec3f wishvel{s.forward.x * fmove + s.right.x * smove, s.forward.y * fmove + s.right.y * smove,
                s.forward.z * fmove + s.right.z * smove};
  wishvel.z += static_cast<float>(s.m.cmd.up_move);
  Wish wish = wish_of(wishvel);
  wish.speed *= scale;
  pull(s, wish, kQ3Accelerate);
  q3_put(ps.origin, sh::mad(q3_vec(ps.origin), s.seconds, q3_vec(ps.velocity)));
}

}  // namespace detail::q3_move

}  // namespace ge::classic
