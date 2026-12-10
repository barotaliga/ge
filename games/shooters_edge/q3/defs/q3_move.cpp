// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// The body half of Quake III Arena's move, step by step (q3_move.hpp, q3_move_step.hpp).
// Precision: every operation is a 32-bit float one in the order written, an integer in a float
// expression first made a float. A double enters in three places only, each result rounded to
// float at once: a square root (of a float), and the view's sines and cosines (of a float angle
// in radians, the degrees times a float 2 pi / 360).
//
// ge:summary Quake III Arena's move's body half: view, duck, water, friction, wish, jump, weapon
// ge:keywords q3 q3-move friction accelerate air-move walk-move water-move fly-move noclip
// ge:keywords grapple jump water-jump duck water-level crash-land weapon-clock holdable
// ge:keywords footsteps bob-cycle animations timers view-angles snap fixed-step
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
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

namespace {

// Degrees to radians, as a float product of float pi.
constexpr float kRadians = 3.14159265358979323846f * 2 / 360;
static_assert(std::bit_cast<uint32_t>(kRadians) == 0x3C8EFA35u);

float sin_of(float radians) {
  return static_cast<float>(core::libm::sin(static_cast<double>(radians)));
}
float cos_of(float radians) {
  return static_cast<float>(core::libm::cos(static_cast<double>(radians)));
}

// A turn's sine and cosine, from degrees.
struct Turn {
  float sin, cos;
};
Turn turn_of(float degrees) {
  const float radians = degrees * kRadians;
  return {sin_of(radians), cos_of(radians)};
}

// The view's axes from its angles (pitch, yaw, roll in degrees): forward by the pitch and the
// yaw, then right and up rolled about it. The roll's products with the pitch's sine come first,
// which is the order the floats are held to.
void view_axes(const float angles[3], Vec3f& forward, Vec3f& right, Vec3f& up) {
  const Turn pitch = turn_of(angles[0]), yaw = turn_of(angles[1]), roll = turn_of(angles[2]);
  const float tipped = roll.sin * pitch.sin, lifted = roll.cos * pitch.sin;
  forward = {pitch.cos * yaw.cos, pitch.cos * yaw.sin, -pitch.sin};
  right = {roll.cos * yaw.sin - tipped * yaw.cos, -(tipped * yaw.sin) - roll.cos * yaw.cos,
           -(roll.sin * pitch.cos)};
  up = {lifted * yaw.cos + roll.sin * yaw.sin, lifted * yaw.sin - roll.sin * yaw.cos,
        roll.cos * pitch.cos};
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

// The animations. A torso or legs animation restarts by flipping its toggle bit; the legs wait
// for their timer unless forced.
void start_torso(Q3PlayerState& ps, int32_t anim) {
  if (ps.move_type >= kQ3MoveDead) return;
  ps.torso_anim = ((ps.torso_anim & kQ3AnimToggle) ^ kQ3AnimToggle) | anim;
}
void start_legs(Q3PlayerState& ps, int32_t anim) {
  if (ps.move_type >= kQ3MoveDead) return;
  if (ps.legs_timer > 0) return;
  ps.legs_anim = ((ps.legs_anim & kQ3AnimToggle) ^ kQ3AnimToggle) | anim;
}
void continue_legs(Q3PlayerState& ps, int32_t anim) {
  if ((ps.legs_anim & ~kQ3AnimToggle) == anim) return;
  if (ps.legs_timer > 0) return;
  start_legs(ps, anim);
}
void continue_torso(Q3PlayerState& ps, int32_t anim) {
  if ((ps.torso_anim & ~kQ3AnimToggle) == anim) return;
  if (ps.torso_timer > 0) return;
  start_torso(ps, anim);
}
void force_legs(Q3PlayerState& ps, int32_t anim) {
  ps.legs_timer = 0;
  start_legs(ps, anim);
}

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

// A wish: the way the player wants to go, and how fast.
struct Wish {
  Vec3f dir;
  float speed = 0;
};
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

// The footstep a surface makes: none, metal or plain.
int32_t footstep_for_surface(const Q3Step& s) {
  if (s.ground.surface_flags & kQ3SurfNoSteps) return kQ3EvNone;
  if (s.ground.surface_flags & kQ3SurfMetalSteps) return kQ3EvFootstepMetal;
  return kQ3EvFootstep;
}

// The water level at the feet (a unit over the box's bottom), the waist and the eyes.
void set_water_level(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  Q3Move& m = s.m;
  m.water_level = 0;
  m.water_type = 0;
  Vec3f point{ps.origin[0], ps.origin[1], ps.origin[2] + static_cast<float>(kQ3BoxMinZ) + 1.0f};
  int32_t cont = s.world.contents(s.world.ctx, point, ps.client);
  if (!(cont & kQ3MaskWater)) return;
  const int32_t sample2 = ps.view_height - kQ3BoxMinZ;
  const int32_t sample1 = sample2 / 2;
  m.water_type = cont;
  m.water_level = 1;
  point.z = ps.origin[2] + static_cast<float>(kQ3BoxMinZ) + static_cast<float>(sample1);
  cont = s.world.contents(s.world.ctx, point, ps.client);
  if (!(cont & kQ3MaskWater)) return;
  m.water_level = 2;
  point.z = ps.origin[2] + static_cast<float>(kQ3BoxMinZ) + static_cast<float>(sample2);
  cont = s.world.contents(s.world.ctx, point, ps.client);
  if (cont & kQ3MaskWater) m.water_level = 3;
}

// The box and the view height: standing, ducked (a negative up wish, or no room to stand), dead.
void check_duck(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  Q3Move& m = s.m;
  if (ps.powerups[kQ3PowerInvulnerability]) {
    if (ps.move_flags & kQ3MfInvulExpand) {
      m.mins = {-42, -42, -42};
      m.maxs = {42, 42, 42};
    } else {
      m.mins = {-15, -15, static_cast<float>(kQ3BoxMinZ)};
      m.maxs = {15, 15, 16};
    }
    ps.move_flags |= kQ3MfDucked;
    ps.view_height = kQ3ViewDucked;
    return;
  }
  ps.move_flags &= ~kQ3MfInvulExpand;

  m.mins = {-15, -15, static_cast<float>(kQ3BoxMinZ)};
  m.maxs.x = 15;
  m.maxs.y = 15;
  if (ps.move_type == kQ3MoveDead) {
    m.maxs.z = -8;
    ps.view_height = kQ3ViewDead;
    return;
  }
  if (m.cmd.up_move < 0) {
    ps.move_flags |= kQ3MfDucked;
  } else if (ps.move_flags & kQ3MfDucked) {
    m.maxs.z = 32;  // stand where the standing box fits
    const Vec3f org = q3_vec(ps.origin);
    const Q3Trace tr = s.trace(org, org);
    if (!tr.all_solid) ps.move_flags &= ~kQ3MfDucked;
  }
  if (ps.move_flags & kQ3MfDucked) {
    m.maxs.z = 16;
    ps.view_height = kQ3ViewDucked;
  } else {
    m.maxs.z = 32;
    ps.view_height = kQ3ViewStand;
  }
}

// How the legs carry a wish on the ground: the animation ahead and backing, how fast the bob
// cycle turns, and whether the feet are heard.
struct Gait {
  int32_t ahead, backing;
  float bob_per_msec;
  bool heard;
};
constexpr Gait kCrouch{kQ3LegsWalkCrouched, kQ3LegsBackCrouched, 0.5f, false};
constexpr Gait kRun{kQ3LegsRun, kQ3LegsBack, 0.4f, true};
constexpr Gait kWalk{kQ3LegsWalk, kQ3LegsBackWalk, 0.3f, false};

// The bob cycle turned by a gait for the step; true when it passed a quarter or three quarters,
// where a foot comes down.
bool foot_falls(Q3Step& s, const Gait& gait) {
  int32_t& cycle = s.ps.bob_cycle;
  const int32_t was = cycle;
  const float turned = static_cast<float>(was) + gait.bob_per_msec * static_cast<float>(s.msec);
  cycle = static_cast<int32_t>(turned) & 255;
  return (((was + 64) ^ (cycle + 64)) & 128) != 0;
}

// The legs' animation and the bob cycle, whose half turns are the footsteps.
void footsteps(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  Q3Move& m = s.m;
  const float* const v = ps.velocity;
  m.xy_speed = sh::root_of(v[0] * v[0] + v[1] * v[1]);
  const bool ducked = (ps.move_flags & kQ3MfDucked) != 0;

  if (ps.ground_entity == kQ3EntityNone) {  // in the air or the water the cycle waits
    if (ps.powerups[kQ3PowerInvulnerability]) continue_legs(ps, kQ3LegsIdleCrouched);
    if (m.water_level > 1) continue_legs(ps, kQ3LegsSwim);
  } else if (m.cmd.forward_move == 0 && m.cmd.right_move == 0) {  // no wish: idle once slow
    if (m.xy_speed >= 5) return;
    ps.bob_cycle = 0;
    continue_legs(ps, ducked ? kQ3LegsIdleCrouched : kQ3LegsIdle);
  } else {
    const Gait& gait = ducked ? kCrouch : (m.cmd.buttons & kQ3ButtonWalking) ? kWalk : kRun;
    continue_legs(ps, (ps.move_flags & kQ3MfBackwardsRun) ? gait.backing : gait.ahead);
    if (!foot_falls(s, gait)) return;
    // Dry ground sounds by its surface, shallows splash, the waist swims, deeper is silent.
    switch (m.water_level) {
      case 0:
        if (gait.heard && !m.no_footsteps) s.event(footstep_for_surface(s));
        break;
      case 1:
        s.event(kQ3EvFootSplash);
        break;
      case 2:
        s.event(kQ3EvSwim);
        break;
      default:
        break;
    }
  }
}

// Into, out of, under and up from water: the surface crossed at the feet, then at the eyes.
void water_events(Q3Step& s) {
  const auto crossing = [&s](int32_t depth, int32_t entered, int32_t left) {
    const bool was = s.previous_water_level >= depth, is = s.m.water_level >= depth;
    if (was != is) s.event(is ? entered : left);
  };
  crossing(1, kQ3EvWaterTouch, kQ3EvWaterLeave);
  crossing(3, kQ3EvWaterUnder, kQ3EvWaterClear);
}

// A weapon the player may hold up: a real one, and carried.
bool carries(const Q3PlayerState& ps, int32_t weapon) {
  return weapon > kQ3WeaponNone && weapon < kQ3TeamArenaWeaponCount &&
         (ps.stats[kQ3StatWeapons] & (1 << weapon)) != 0;
}

// The switch's two halves: the weapon in hand goes down for 200 ms, the wished one (or none,
// when it is not carried) comes up for 250.
void lower_weapon(Q3Step& s, int32_t wished) {
  Q3PlayerState& ps = s.ps;
  if (!carries(ps, wished) || ps.weapon_state == kQ3WeaponDropping) return;
  s.event(kQ3EvChangeWeapon);
  ps.weapon_state = kQ3WeaponDropping;
  ps.weapon_time += 200;
  start_torso(ps, kQ3TorsoDrop);
}
void raise_weapon(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  ps.weapon_time += 250;
  ps.weapon_state = kQ3WeaponRaising;
  ps.weapon = carries(ps, s.m.cmd.weapon) ? s.m.cmd.weapon : int32_t{kQ3WeaponNone};
  start_torso(ps, kQ3TorsoRaise);
}

// The weapon's clock: the holdable's use, the switch (200 down, 250 up), and the fire, which
// takes a round, raises the fire event for the rules to act on, and sets the time to the next.
void weapon(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  const Q3Move& m = s.m;
  if (ps.move_flags & kQ3MfRespawned) return;  // not until every button is up
  if (ps.persistant[kQ3PersTeam] == kQ3TeamSpectator) return;
  if (ps.stats[kQ3StatHealth] <= 0) {
    ps.weapon = kQ3WeaponNone;
    return;
  }

  if (m.cmd.buttons & kQ3ButtonUseHoldable) {
    if (!(ps.move_flags & kQ3MfUseItemHeld)) {
      const int32_t holdable = q3_holdable_of(ps.stats[kQ3StatHoldable]);
      // A medkit is kept by a player 25 over full health.
      if (!(holdable == kQ3HoldMedkit &&
            ps.stats[kQ3StatHealth] >= ps.stats[kQ3StatMaxHealth] + 25)) {
        ps.move_flags |= kQ3MfUseItemHeld;
        s.event(kQ3EvUseItem0 + holdable);
        ps.stats[kQ3StatHoldable] = 0;
      }
      return;
    }
  } else {
    ps.move_flags &= ~kQ3MfUseItemHeld;
  }

  if (ps.weapon_time > 0) ps.weapon_time -= s.msec;

  // A switch may start once a shot's time is out, and at any time while lowering or raising.
  if (ps.weapon_time <= 0 || ps.weapon_state != kQ3WeaponFiring) {
    if (ps.weapon != m.cmd.weapon) lower_weapon(s, m.cmd.weapon);
  }
  if (ps.weapon_time > 0) return;

  if (ps.weapon_state == kQ3WeaponDropping) {
    raise_weapon(s);
    return;
  }
  if (ps.weapon_state == kQ3WeaponRaising) {
    ps.weapon_state = kQ3WeaponReady;
    start_torso(ps, ps.weapon == kQ3Gauntlet ? kQ3TorsoStand2 : kQ3TorsoStand);
    return;
  }

  if (!(m.cmd.buttons & kQ3ButtonAttack)) {
    ps.weapon_time = 0;
    ps.weapon_state = kQ3WeaponReady;
    return;
  }

  const bool slot = ps.weapon >= 0 && ps.weapon < kQ3MaxWeapons;
  const Q3WornClock* worn = slot ? m.worn : nullptr;
  if (ps.weapon == kQ3Gauntlet && !(worn != nullptr && worn->swings)) {
    if (!m.gauntlet_hit) {  // the gauntlet fires only on a touch
      ps.weapon_time = 0;
      ps.weapon_state = kQ3WeaponReady;
      return;
    }
    start_torso(ps, kQ3TorsoAttack2);
  } else {
    start_torso(ps, kQ3TorsoAttack);
  }
  ps.weapon_state = kQ3WeaponFiring;

  // The weapon is the state's own number: one outside the ammo slots has no rounds.
  if (!slot || !ps.ammo[ps.weapon]) {
    s.event(kQ3EvNoAmmo);
    ps.weapon_time += 500;
    return;
  }
  int32_t& rounds = ps.ammo[ps.weapon];
  const int32_t takes = worn != nullptr && worn->cost[ps.weapon] > 1 ? worn->cost[ps.weapon] : 1;
  if (rounds != -1) rounds -= takes < rounds ? takes : rounds;  // -1: never runs out

  s.event(kQ3EvFireWeapon);
  const int32_t worn_add = worn != nullptr ? worn->refire_ms[ps.weapon] : 0;
  const int32_t add = worn_add > 0 ? worn_add : q3_refire_ms(ps.weapon);
  // Team Arena's scout fires half again as fast; its ammo regen as haste does (not both).
  const int32_t held = q3_persistent_of(ps.stats[kQ3StatPersistent]);
  const float quicker = held == kQ3PowerScout                                     ? kQ3ScoutRefire
                        : held == kQ3PowerAmmoRegen || ps.powerups[kQ3PowerHaste] ? kQ3HasteRefire
                                                                                  : 1;
  ps.weapon_time += quicker == 1 ? add : static_cast<int32_t>(static_cast<float>(add) / quicker);
}

void torso_animation(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  if (ps.weapon_state == kQ3WeaponReady)
    continue_torso(ps, ps.weapon == kQ3Gauntlet ? kQ3TorsoStand2 : kQ3TorsoStand);
}

void animate(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  if ((s.m.cmd.buttons & kQ3ButtonGesture) && ps.torso_timer == 0) {
    start_torso(ps, kQ3TorsoGesture);
    ps.torso_timer = kQ3GestureTimer;
    s.event(kQ3EvTaunt);
  }
}

void drop_timers(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  if (ps.move_time) {
    if (s.msec >= ps.move_time) {
      ps.move_flags &= ~kQ3MfAllTimes;
      ps.move_time = 0;
    } else {
      ps.move_time -= s.msec;
    }
  }
  if (ps.legs_timer > 0) {
    ps.legs_timer -= s.msec;
    if (ps.legs_timer < 0) ps.legs_timer = 0;
  }
  if (ps.torso_timer > 0) {
    ps.torso_timer -= s.msec;
    if (ps.torso_timer < 0) ps.torso_timer = 0;
  }
}

void put_bit(int32_t& bits, int32_t bit, bool on) { bits = on ? (bits | bit) : (bits & ~bit); }

// What the command's buttons and wishes mean for the state before anything moves.
void hear_command(Q3PlayerState& ps, Q3Move& m) {
  Q3Command& cmd = m.cmd;
  const bool alive = ps.stats[kQ3StatHealth] > 0;
  if (!alive) m.trace_mask &= ~kQ3Body;  // a corpse passes through bodies

  // A run is never a walk, whatever the button says.
  if (std::max(std::abs(cmd.forward_move), std::abs(cmd.right_move)) > 64)
    cmd.buttons &= ~kQ3ButtonWalking;

  // The firing flag is for the weapons that fire a steady beam; a weapon number outside the
  // ammo slots has no rounds.
  const bool waits_for_release = (ps.move_flags & kQ3MfRespawned) != 0;
  const bool loaded = ps.weapon >= 0 && ps.weapon < kQ3MaxWeapons && ps.ammo[ps.weapon] != 0;
  const bool attacks = (cmd.buttons & kQ3ButtonAttack) != 0;
  put_bit(ps.entity_flags, kQ3EfFiring,
          attacks && loaded && !waits_for_release && ps.move_type != kQ3MoveIntermission);
  if (alive && !(cmd.buttons & (kQ3ButtonAttack | kQ3ButtonUseHoldable)))
    ps.move_flags &= ~kQ3MfRespawned;

  // Talking: nothing else is heard.
  const bool talking = (cmd.buttons & kQ3ButtonTalk) != 0;
  put_bit(ps.entity_flags, kQ3EfTalk, talking);
  if (talking) {
    cmd.buttons = kQ3ButtonTalk;
    cmd.forward_move = cmd.right_move = cmd.up_move = 0;
  }
}

// The step's time (the command's time is its end, 1..200 ms on) and where it starts from.
void open_step(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  s.msec = std::clamp(s.m.cmd.server_time - ps.command_time, 1, 200);
  s.seconds = static_cast<float>(s.msec) * 0.001f;
  ps.command_time = s.m.cmd.server_time;
  s.previous_velocity = q3_vec(ps.velocity);
  s.previous_origin = q3_vec(ps.origin);
}

// The view for the step, and what the wishes do to the flags that outlast it.
void face(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  Q3Command& cmd = s.m.cmd;
  q3_view_angles(ps, cmd);
  const ge::shooter::ViewAxes axes = q3_view_axes(ps.view_angles);
  s.forward = axes.forward;
  s.right = axes.right;
  s.up = axes.up;

  if (cmd.up_move < 10) ps.move_flags &= ~kQ3MfJumpHeld;
  // Backpedalling keeps its animation while coasting: only a wish ahead or to a side ends it.
  if (cmd.forward_move != 0 || cmd.right_move != 0)
    put_bit(ps.move_flags, kQ3MfBackwardsRun, cmd.forward_move < 0);
  if (ps.move_type >= kQ3MoveDead) cmd.forward_move = cmd.right_move = cmd.up_move = 0;
}

// A player in the world: the surroundings sensed, the one way of moving that applies, then what
// the move left behind (ground, water, weapon, legs, sounds).
void move_in_world(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  set_water_level(s);
  s.previous_water_level = s.m.water_level;
  check_duck(s);
  q3_find_ground(s);
  if (ps.move_type == kQ3MoveDead) dead_move(s);
  drop_timers(s);
  // A ladder just ahead, on a map whose brushes carry one; never for the dead or in a water jump.
  s.ladder = false;
  if (s.world.ladder != 0 && ps.move_type != kQ3MoveDead && !(ps.move_flags & kQ3MfTimeWaterJump)) {
    const Vec3f at = q3_vec(ps.origin);
    const Q3Trace t =
        s.world.trace(s.world.ctx, at, s.m.mins, s.m.maxs, sh::ladder_probe_end(at, s.forward),
                      ps.client, s.m.trace_mask | s.world.ladder);
    s.ladder = sh::ladder_ahead(t.fraction, (t.contents & s.world.ladder) ? sh::kSqLadder : 0);
  }

  if (ps.powerups[kQ3PowerInvulnerability]) {
    hold_still(s);  // in the sphere nothing moves
  } else if (ps.powerups[kQ3PowerFlight]) {
    fly_move(s);  // no jump, its own friction
  } else if (ps.move_flags & kQ3MfGrapplePull) {
    grapple_move(s);
    air_move(s);  // a little wiggle on the line
  } else if (ps.move_flags & kQ3MfTimeWaterJump) {
    water_jump_move(s);
  } else if (s.ladder) {
    ladder_move(s);
  } else if (s.m.water_level > 1) {
    water_move(s);
  } else if (s.walking) {
    walk_move(s);
  } else {
    air_move(s);
  }

  animate(s);
  q3_find_ground(s);
  set_water_level(s);
  weapon(s);
  torso_animation(s);
  footsteps(s);
  water_events(s);

  // Whole units a second: the state is sent in fewer bits, and both ends move from the same.
  for (float& part : ps.velocity) part = q3_snap(part);
}

// One step of the move, to the command's time.
void advance(Q3PlayerState& ps, Q3Move& m, const Q3World& world) {
  m.touch_count = 0;
  m.water_level = m.water_type = 0;
  hear_command(ps, m);
  Q3Step s{ps, m, world};
  open_step(s);
  face(s);
  switch (ps.move_type) {
    case kQ3MoveSpectator:
      check_duck(s);
      fly_move(s);
      drop_timers(s);
      break;
    case kQ3MoveNoclip:
      noclip_move(s);
      drop_timers(s);
      break;
    case kQ3MoveFreeze:
    case kQ3MoveIntermission:
    case kQ3MoveSoloIntermission:
      break;  // held where it is
    default:
      move_in_world(s);
      break;
  }
}

Q3Trace brush_trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t /*pass*/,
                    int32_t mask) {
  auto& tracer = *static_cast<ge::brush::BrushTracer*>(ctx);
  const float s[3] = {start.x, start.y, start.z}, e[3] = {end.x, end.y, end.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const ge::brush::Trace t = tracer.trace(s, e, lo, hi, mask, 0);
  Q3Trace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = {t.end[0], t.end[1], t.end[2]};
  out.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
  out.surface_flags = t.flags;
  out.contents = t.contents;
  out.entity = t.fraction != 1 ? kQ3EntityWorld : kQ3EntityNone;
  return out;
}

int32_t brush_contents(void* ctx, Vec3f p, int32_t /*pass*/) {
  auto& tracer = *static_cast<ge::brush::BrushTracer*>(ctx);
  const float at[3] = {p.x, p.y, p.z};
  return tracer.contents(at);
}

}  // namespace

float q3_snap(float v) { return snap_whole(v); }

ge::shooter::ViewAxes q3_view_axes(const float angles[3]) {
  ge::shooter::ViewAxes axes;
  view_axes(angles, axes.forward, axes.right, axes.up);
  return axes;
}

void q3_jump_animation(Q3Step& s) {
  if (s.m.cmd.forward_move >= 0) {
    force_legs(s.ps, kQ3LegsJump);
    s.ps.move_flags &= ~kQ3MfBackwardsJump;
  } else {
    force_legs(s.ps, kQ3LegsJumpBack);
    s.ps.move_flags |= kQ3MfBackwardsJump;
  }
}

// A fall inside one step: the vertical speed the step began with, the pull on it (downward is
// negative) and the height change actually made. The speed at the ground is worked out exactly
// from these, since the velocity at the step's end overshoots the landing.
struct Fall {
  float began, pull, dropped;
  // The speed at the ground, squared: negative when the ground was never reached this way.
  float reach() const { return began * began + (2 * pull) * dropped; }
  // The speed at the ground: the pull over the time it took to get there.
  float speed_at_ground() const {
    const float when = (-began - sh::root_of(reach())) / pull;
    return began + when * pull;
  }
};

// What a landing sounds like by its hardness, hardest first; below the last a plain footstep.
struct Thud {
  float over;
  int32_t event;
  bool living_only;  // a pain sound: not the dead's
};
constexpr Thud kThuds[] = {
    {60, kQ3EvFallFar, false}, {40, kQ3EvFallMedium, true}, {7, kQ3EvFallShort, false}};

void q3_crash_land(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  force_legs(ps, (ps.move_flags & kQ3MfBackwardsJump) ? kQ3LegsLandBack : kQ3LegsLand);
  ps.legs_timer = kQ3LandTimer;

  const Fall fall{s.previous_velocity.z, static_cast<float>(-ps.gravity),
                  ps.origin[2] - s.previous_origin.z};
  if (fall.reach() < 0) return;
  // The speed squared over 10000 is how hard it was.
  float hardness = fall.speed_at_ground();
  hardness = hardness * hardness * 0.0001f;
  if (ps.move_flags & kQ3MfDucked) hardness *= 2;  // a ducked landing is twice as hard
  // Water breaks the fall by its depth; under it there is no landing at all.
  if (s.m.water_level == 3) return;
  if (s.m.water_level == 2) hardness *= 0.25f;
  if (s.m.water_level == 1) hardness *= 0.5f;
  if (hardness < 1) return;

  ps.bob_cycle = 0;                                      // the footsteps start over
  if (s.ground.surface_flags & kQ3SurfNoDamage) return;  // a jump pad's: landed on in silence
  for (const Thud& thud : kThuds) {
    if (!(hardness > thud.over)) continue;
    if (!thud.living_only || ps.stats[kQ3StatHealth] > 0) s.event(thud.event);
    return;
  }
  s.event(footstep_for_surface(s));
}

void q3_touch_jump_pad(Q3PlayerState& ps, int32_t pad, Vec3f launch) {
  if (ps.move_type != kQ3MoveNormal || ps.powerups[kQ3PowerFlight]) return;
  if (ps.jumppad_entity != pad) {
    // The launch's pitch in degrees, 0..360 upward, every step a float one; then as the angle a
    // view would hold (negated, wrapped to a 16-bit turn and to -180..180), its size against 45.
    float pitch;
    if (launch.x == 0 && launch.y == 0) {
      pitch = launch.z > 0 ? 90.0f : 270.0f;
    } else {
      const float flat = sh::root_of(launch.x * launch.x + launch.y * launch.y);
      pitch = static_cast<float>(
                  core::libm::atan2(static_cast<double>(launch.z), static_cast<double>(flat))) *
              180.0f / 3.14159265358979323846f;
      if (pitch < 0) pitch += 360.0f;
    }
    float held = (360.0f / 65536) *
                 static_cast<float>(static_cast<int32_t>(-pitch * (65536 / 360.0f)) & 65535);
    if (held > 180.0f) held -= 360.0f;
    q3_add_event(ps, kQ3EvJumpPad, (held < 0 ? -held : held) < 45 ? 0 : 1);
  }
  ps.jumppad_entity = pad;
  ps.jumppad_frame = ps.move_frame_count;
  ps.velocity[0] = launch.x;
  ps.velocity[1] = launch.y;
  ps.velocity[2] = launch.z;
}

// The view is the command's turns and the state's own offset, each a 16-bit turn that wraps;
// the pitch stops short of straight up and down, the offset taking up what the command overran.
void q3_view_angles(Q3PlayerState& ps, const Q3Command& cmd) {
  const bool between_maps =
      ps.move_type == kQ3MoveIntermission || ps.move_type == kQ3MoveSoloIntermission;
  const bool corpse = ps.move_type != kQ3MoveSpectator && ps.stats[kQ3StatHealth] <= 0;
  if (between_maps || corpse) return;

  constexpr float kDegreesATurn = 360.0f / 65536;
  constexpr int32_t kSteepest = 16000;
  const auto wrapped = [&](int axis) {
    const uint32_t sum =
        static_cast<uint32_t>(cmd.angles[axis]) + static_cast<uint32_t>(ps.delta_angles[axis]);
    return static_cast<int32_t>(static_cast<int16_t>(sum));
  };
  const int32_t pitch = std::clamp(wrapped(0), -kSteepest, kSteepest);
  if (pitch != wrapped(0)) ps.delta_angles[0] = pitch - cmd.angles[0];
  ps.view_angles[0] = static_cast<float>(pitch) * kDegreesATurn;
  ps.view_angles[1] = static_cast<float>(wrapped(1)) * kDegreesATurn;
  ps.view_angles[2] = static_cast<float>(wrapped(2)) * kDegreesATurn;
}

// A command is moved in slices no longer than the fixed step (66 ms without one), each to its
// own end time. One older than the state is dropped; one more than a second ahead moves only
// its last second.
void q3_move(Q3PlayerState& ps, Q3Move& m, const Q3World& world) {
  m.mins = m.maxs = {};
  m.xy_speed = 0;
  m.met = 0;
  m.touch_count = 0;
  m.water_level = m.water_type = 0;

  const int32_t until = m.cmd.server_time;
  if (until < ps.command_time) return;
  ps.command_time = std::max(ps.command_time, until - 1000);
  ps.move_frame_count = (ps.move_frame_count + 1) & ((1 << kQ3MoveFrameBits) - 1);

  const int32_t longest = m.fixed_msec > 0 ? m.fixed_msec : 66;
  for (int32_t left = until - ps.command_time; left != 0; left = until - ps.command_time) {
    m.cmd.server_time = ps.command_time + std::min(left, longest);
    advance(ps, m, world);
    // A jump held through a slice stays pressed for the next, so it cannot fire twice.
    if (ps.move_flags & kQ3MfJumpHeld) m.cmd.up_move = 20;
  }
}

Q3World Q3BrushWorld::world() {
  const bool rungs = tracer != nullptr && tracer->map().family == ge::brush::Family::v38;
  return {tracer, brush_trace, brush_contents, rungs ? sh::kSqLadder : 0};
}

}  // namespace ge::classic
