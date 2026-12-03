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
#include "classic/q3_move.hpp"

#include <bit>
#include <cstdlib>

#include "brush/trace.hpp"
#include "classic/q3_arms.hpp"
#include "classic/q3_items.hpp"
#include "classic/q3_move_step.hpp"
#include "core/libm/libm.hpp"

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

// The wish's pull: speed is added along the wish's direction until the velocity's part along it
// reaches the wish speed. Only that part is measured, so a wish held to the side of a fast
// velocity keeps adding: the strafe jump.
void accelerate(Q3Step& s, Vec3f wishdir, float wishspeed, float accel) {
  Q3PlayerState& ps = s.ps;
  const float currentspeed = sh::dot(q3_vec(ps.velocity), wishdir);
  const float addspeed = wishspeed - currentspeed;
  if (addspeed <= 0) return;
  float accelspeed = accel * s.seconds * wishspeed;
  if (accelspeed > addspeed) accelspeed = addspeed;
  ps.velocity[0] += accelspeed * wishdir.x;
  ps.velocity[1] += accelspeed * wishdir.y;
  ps.velocity[2] += accelspeed * wishdir.z;
}

// The air's pull, by the feel: its own rate, and under a feel that holds the wish (`air_wish_cap`)
// the gain measured against the held wish while the rate still takes the whole one, so a wish
// held to the side of the velocity keeps adding however fast the player goes.
void air_accelerate(Q3Step& s, Vec3f wishdir, float wishspeed) {
  const Q3Feel& feel = s.m.feel;
  if (feel.air_wish_cap <= 0 || wishspeed <= feel.air_wish_cap) {
    accelerate(s, wishdir, wishspeed, feel.air_accelerate);
    return;
  }
  Q3PlayerState& ps = s.ps;
  const float room = feel.air_wish_cap - sh::dot(q3_vec(ps.velocity), wishdir);
  if (room <= 0) return;
  float gain = feel.air_accelerate * wishspeed * s.seconds;
  if (gain > room) gain = room;
  q3_put(ps.velocity, sh::mad(q3_vec(ps.velocity), gain, wishdir));
}

// What a command's three wishes are worth in speed: the state's speed at full deflection of the
// largest, whatever the others are, so a diagonal runs no faster.
float command_scale(const Q3PlayerState& ps, const Q3Command& cmd) {
  int max = std::abs(cmd.forward_move);
  if (std::abs(cmd.right_move) > max) max = std::abs(cmd.right_move);
  if (std::abs(cmd.up_move) > max) max = std::abs(cmd.up_move);
  if (!max) return 0;
  const float total =
      sh::root_of(static_cast<float>(cmd.forward_move * cmd.forward_move +
                                     cmd.right_move * cmd.right_move + cmd.up_move * cmd.up_move));
  return static_cast<float>(ps.speed) * static_cast<float>(max) / (127.0f * total);
}

// Which of eight ways the wish runs against the view, for the legs' turn.
void set_movement_dir(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  const int8_t f = s.m.cmd.forward_move, r = s.m.cmd.right_move;
  if (f || r) {
    if (r == 0 && f > 0)
      ps.movement_dir = 0;
    else if (r < 0 && f > 0)
      ps.movement_dir = 1;
    else if (r < 0 && f == 0)
      ps.movement_dir = 2;
    else if (r < 0 && f < 0)
      ps.movement_dir = 3;
    else if (r == 0 && f < 0)
      ps.movement_dir = 4;
    else if (r > 0 && f < 0)
      ps.movement_dir = 5;
    else if (r > 0 && f == 0)
      ps.movement_dir = 6;
    else if (r > 0 && f > 0)
      ps.movement_dir = 7;
  } else {
    // Standing still after a sidestep: the nearest diagonal, so the legs do not stop crooked.
    if (ps.movement_dir == 2)
      ps.movement_dir = 1;
    else if (ps.movement_dir == 6)
      ps.movement_dir = 7;
  }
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
  Vec3f wishdir = wishvel;
  float wishspeed = sh::normalize(wishdir);
  if (wishspeed > static_cast<float>(ps.speed) * s.m.feel.swim_scale)
    wishspeed = static_cast<float>(ps.speed) * s.m.feel.swim_scale;
  accelerate(s, wishdir, wishspeed, s.m.feel.water_accelerate);

  // Up a slope under water at the speed it had.
  if (s.ground_plane && sh::dot(q3_vec(ps.velocity), s.ground.normal) < 0) {
    const float vel = sh::length(q3_vec(ps.velocity));
    Vec3f v = q3_clip_velocity(q3_vec(ps.velocity), s.ground.normal, kQ3Overclip);
    sh::normalize(v);
    q3_put(ps.velocity, v * vel);
  }
  q3_carry(s, sh::CollideMedium::water, false);
}

// Flight (the power, and a spectator): friction, the wish in three dimensions, no gravity.
void fly_move(Q3Step& s) {
  friction(s);
  const float scale = command_scale(s.ps, s.m.cmd);
  Vec3f wishvel;
  if (scale != 0) wishvel = wish_3d(s, scale);
  Vec3f wishdir = wishvel;
  const float wishspeed = sh::normalize(wishdir);
  accelerate(s, wishdir, wishspeed, kQ3FlyAccelerate);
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
  Vec3f wishdir = wishvel;
  float wishspeed = sh::normalize(wishdir);
  wishspeed *= scale;
  air_accelerate(s, wishdir, wishspeed);

  // A plane too steep to stand on is still slid along.
  if (s.ground_plane)
    q3_put(ps.velocity, q3_clip_velocity(q3_vec(ps.velocity), s.ground.normal, kQ3Overclip));
  q3_carry(s, sh::CollideMedium::air, true);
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
  Vec3f wishdir = wishvel;
  float wishspeed = sh::normalize(wishdir);
  wishspeed *= scale;

  if (ps.move_flags & kQ3MfDucked) {
    if (wishspeed > static_cast<float>(ps.speed) * kQ3DuckScale)
      wishspeed = static_cast<float>(ps.speed) * kQ3DuckScale;
  }
  // Wading: slower by the depth, down to the swimmer's share at the eyes.
  if (s.m.water_level) {
    float water_scale = static_cast<float>(s.m.water_level) / 3.0f;
    water_scale = 1.0f - (1.0f - s.m.feel.swim_scale) * water_scale;
    if (wishspeed > static_cast<float>(ps.speed) * water_scale)
      wishspeed = static_cast<float>(ps.speed) * water_scale;
  }

  // On a slick surface, or just knocked back, the ground holds no better than the air.
  const bool loose =
      (s.ground.surface_flags & kQ3SurfSlick) || (ps.move_flags & kQ3MfTimeKnockback);
  accelerate(s, wishdir, wishspeed, loose ? kQ3AirAccelerate : s.m.feel.accelerate);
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
  Vec3f wishdir = wishvel;
  float wishspeed = sh::normalize(wishdir);
  wishspeed *= scale;
  accelerate(s, wishdir, wishspeed, kQ3Accelerate);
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

// The legs' animation and the bob cycle, whose half turns are the footsteps.
void footsteps(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  Q3Move& m = s.m;
  m.xy_speed = sh::root_of(ps.velocity[0] * ps.velocity[0] + ps.velocity[1] * ps.velocity[1]);

  if (ps.ground_entity == kQ3EntityNone) {
    if (ps.powerups[kQ3PowerInvulnerability]) continue_legs(ps, kQ3LegsIdleCrouched);
    if (m.water_level > 1) continue_legs(ps, kQ3LegsSwim);  // the cycle waits in the air
    return;
  }
  if (!m.cmd.forward_move && !m.cmd.right_move) {
    if (m.xy_speed < 5) {
      ps.bob_cycle = 0;
      continue_legs(ps, (ps.move_flags & kQ3MfDucked) ? kQ3LegsIdleCrouched : kQ3LegsIdle);
    }
    return;
  }

  bool footstep = false;
  float bobmove = 0;
  const bool back = ps.move_flags & kQ3MfBackwardsRun;
  if (ps.move_flags & kQ3MfDucked) {
    bobmove = 0.5f;  // the ducked bob faster and step silently
    continue_legs(ps, back ? kQ3LegsBackCrouched : kQ3LegsWalkCrouched);
  } else if (!(m.cmd.buttons & kQ3ButtonWalking)) {
    bobmove = 0.4f;
    continue_legs(ps, back ? kQ3LegsBack : kQ3LegsRun);
    footstep = true;
  } else {
    bobmove = 0.3f;
    continue_legs(ps, back ? kQ3LegsBackWalk : kQ3LegsWalk);
  }

  const int32_t old = ps.bob_cycle;
  ps.bob_cycle =
      static_cast<int32_t>(static_cast<float>(old) + bobmove * static_cast<float>(s.msec)) & 255;
  if (((old + 64) ^ (ps.bob_cycle + 64)) & 128) {
    if (m.water_level == 0) {
      if (footstep && !m.no_footsteps) s.event(footstep_for_surface(s));
    } else if (m.water_level == 1) {
      s.event(kQ3EvFootSplash);
    } else if (m.water_level == 2) {
      s.event(kQ3EvSwim);
    }  // under water: silence
  }
}

// Into, out of, under and up from water.
void water_events(Q3Step& s) {
  const int32_t before = s.previous_water_level, now = s.m.water_level;
  if (!before && now) s.event(kQ3EvWaterTouch);
  if (before && !now) s.event(kQ3EvWaterLeave);
  if (before != 3 && now == 3) s.event(kQ3EvWaterUnder);
  if (before == 3 && now != 3) s.event(kQ3EvWaterClear);
}

void begin_weapon_change(Q3Step& s, int32_t weapon) {
  Q3PlayerState& ps = s.ps;
  if (weapon <= kQ3WeaponNone || weapon >= kQ3WeaponCount) return;
  if (!(ps.stats[kQ3StatWeapons] & (1 << weapon))) return;
  if (ps.weapon_state == kQ3WeaponDropping) return;
  s.event(kQ3EvChangeWeapon);
  ps.weapon_state = kQ3WeaponDropping;
  ps.weapon_time += 200;
  start_torso(ps, kQ3TorsoDrop);
}

void finish_weapon_change(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  int32_t weapon = s.m.cmd.weapon;
  if (weapon < kQ3WeaponNone || weapon >= kQ3WeaponCount) weapon = kQ3WeaponNone;
  if (!(ps.stats[kQ3StatWeapons] & (1 << weapon))) weapon = kQ3WeaponNone;
  ps.weapon = weapon;
  ps.weapon_state = kQ3WeaponRaising;
  ps.weapon_time += 250;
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
    if (ps.weapon != m.cmd.weapon) begin_weapon_change(s, m.cmd.weapon);
  }
  if (ps.weapon_time > 0) return;

  if (ps.weapon_state == kQ3WeaponDropping) {
    finish_weapon_change(s);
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

  if (ps.weapon == kQ3Gauntlet) {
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
  const bool slot = ps.weapon >= 0 && ps.weapon < kQ3MaxWeapons;
  if (!slot || !ps.ammo[ps.weapon]) {
    s.event(kQ3EvNoAmmo);
    ps.weapon_time += 500;
    return;
  }
  if (ps.ammo[ps.weapon] != -1) --ps.ammo[ps.weapon];  // -1: never runs out

  s.event(kQ3EvFireWeapon);
  ps.weapon_time += q3_refire_ms(ps.weapon, ps.powerups[kQ3PowerHaste] != 0);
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

// One step: the command's time is the step's end.
void step(Q3PlayerState& ps, Q3Move& m, const Q3World& world) {
  m.touch_count = 0;
  m.water_type = 0;
  m.water_level = 0;

  if (ps.stats[kQ3StatHealth] <= 0) m.trace_mask &= ~kQ3Body;  // a corpse passes through bodies

  // A run is never a walk, whatever the button says.
  if (std::abs(m.cmd.forward_move) > 64 || std::abs(m.cmd.right_move) > 64)
    m.cmd.buttons &= ~kQ3ButtonWalking;

  if (m.cmd.buttons & kQ3ButtonTalk)
    ps.entity_flags |= kQ3EfTalk;
  else
    ps.entity_flags &= ~kQ3EfTalk;

  // The firing flag, for the weapons that fire a steady beam. A weapon number outside the ammo
  // slots has no rounds.
  const bool has_ammo = ps.weapon >= 0 && ps.weapon < kQ3MaxWeapons && ps.ammo[ps.weapon];
  if (!(ps.move_flags & kQ3MfRespawned) && ps.move_type != kQ3MoveIntermission &&
      (m.cmd.buttons & kQ3ButtonAttack) && has_ammo)
    ps.entity_flags |= kQ3EfFiring;
  else
    ps.entity_flags &= ~kQ3EfFiring;

  if (ps.stats[kQ3StatHealth] > 0 && !(m.cmd.buttons & (kQ3ButtonAttack | kQ3ButtonUseHoldable)))
    ps.move_flags &= ~kQ3MfRespawned;

  // Talking: nothing else is heard.
  if (m.cmd.buttons & kQ3ButtonTalk) {
    m.cmd.buttons = kQ3ButtonTalk;
    m.cmd.forward_move = 0;
    m.cmd.right_move = 0;
    m.cmd.up_move = 0;
  }

  Q3Step s{ps, m, world};
  s.msec = m.cmd.server_time - ps.command_time;
  if (s.msec < 1)
    s.msec = 1;
  else if (s.msec > 200)
    s.msec = 200;
  ps.command_time = m.cmd.server_time;
  s.previous_origin = q3_vec(ps.origin);
  s.previous_velocity = q3_vec(ps.velocity);
  s.seconds = static_cast<float>(s.msec) * 0.001f;

  q3_view_angles(ps, m.cmd);
  view_axes(ps.view_angles, s.forward, s.right, s.up);

  if (m.cmd.up_move < 10) ps.move_flags &= ~kQ3MfJumpHeld;

  // Backpedalling keeps its animation while coasting.
  if (m.cmd.forward_move < 0)
    ps.move_flags |= kQ3MfBackwardsRun;
  else if (m.cmd.forward_move > 0 || (m.cmd.forward_move == 0 && m.cmd.right_move))
    ps.move_flags &= ~kQ3MfBackwardsRun;

  if (ps.move_type >= kQ3MoveDead) {
    m.cmd.forward_move = 0;
    m.cmd.right_move = 0;
    m.cmd.up_move = 0;
  }

  if (ps.move_type == kQ3MoveSpectator) {
    check_duck(s);
    fly_move(s);
    drop_timers(s);
    return;
  }
  if (ps.move_type == kQ3MoveNoclip) {
    noclip_move(s);
    drop_timers(s);
    return;
  }
  if (ps.move_type == kQ3MoveFreeze) return;
  if (ps.move_type == kQ3MoveIntermission || ps.move_type == kQ3MoveSoloIntermission) return;

  set_water_level(s);
  s.previous_water_level = m.water_level;
  check_duck(s);
  q3_find_ground(s);
  if (ps.move_type == kQ3MoveDead) dead_move(s);
  drop_timers(s);

  if (ps.powerups[kQ3PowerFlight]) {
    fly_move(s);  // no jump, its own friction
  } else if (ps.move_flags & kQ3MfGrapplePull) {
    grapple_move(s);
    air_move(s);  // a little wiggle on the line
  } else if (ps.move_flags & kQ3MfTimeWaterJump) {
    water_jump_move(s);
  } else if (m.water_level > 1) {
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
  ps.velocity[0] = q3_snap(ps.velocity[0]);
  ps.velocity[1] = q3_snap(ps.velocity[1]);
  ps.velocity[2] = q3_snap(ps.velocity[2]);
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
  ge::shooter::ViewAxes a;
  view_axes(angles, a.forward, a.right, a.up);
  return a;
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

// The landing's speed is worked out exactly: the fall is solved over the height actually
// dropped in the step (a quadratic in the step's time) from the velocity it began with, since
// the velocity at the step's end overshoots. Its square over 10000 picks the event.
void q3_crash_land(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  force_legs(ps, (ps.move_flags & kQ3MfBackwardsJump) ? kQ3LegsLandBack : kQ3LegsLand);
  ps.legs_timer = kQ3LandTimer;

  const float dist = ps.origin[2] - s.previous_origin.z;
  const float vel = s.previous_velocity.z;
  const auto acc = static_cast<float>(-ps.gravity);
  const float a = acc / 2;
  const float b = vel;
  const float c = -dist;
  const float den = b * b - 4 * a * c;
  if (den < 0) return;
  const float t = (-b - sh::root_of(den)) / (2 * a);
  float delta = vel + t * acc;
  delta = delta * delta * 0.0001f;

  if (ps.move_flags & kQ3MfDucked) delta *= 2;  // a ducked landing is twice as hard
  if (s.m.water_level == 3) return;             // none under water
  if (s.m.water_level == 2) delta *= 0.25f;
  if (s.m.water_level == 1) delta *= 0.5f;
  if (delta < 1) return;

  // A surface marked harmless (a jump pad's) is landed on in silence.
  if (!(s.ground.surface_flags & kQ3SurfNoDamage)) {
    if (delta > 60) {
      s.event(kQ3EvFallFar);
    } else if (delta > 40) {
      if (ps.stats[kQ3StatHealth] > 0) s.event(kQ3EvFallMedium);  // a pain sound: not the dead's
    } else if (delta > 7) {
      s.event(kQ3EvFallShort);
    } else {
      s.event(footstep_for_surface(s));
    }
  }
  ps.bob_cycle = 0;  // the footsteps start over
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

void q3_view_angles(Q3PlayerState& ps, const Q3Command& cmd) {
  if (ps.move_type == kQ3MoveIntermission || ps.move_type == kQ3MoveSoloIntermission) return;
  if (ps.move_type != kQ3MoveSpectator && ps.stats[kQ3StatHealth] <= 0) return;
  for (int i = 0; i < 3; ++i) {
    auto temp = static_cast<int16_t>(static_cast<uint32_t>(cmd.angles[i]) +
                                     static_cast<uint32_t>(ps.delta_angles[i]));
    if (i == 0) {  // the pitch stops short of straight up and down
      if (temp > 16000) {
        ps.delta_angles[i] = 16000 - cmd.angles[i];
        temp = 16000;
      } else if (temp < -16000) {
        ps.delta_angles[i] = -16000 - cmd.angles[i];
        temp = -16000;
      }
    }
    ps.view_angles[i] = static_cast<float>(temp) * (360.0f / 65536);
  }
}

void q3_move(Q3PlayerState& ps, Q3Move& m, const Q3World& world) {
  m.touch_count = 0;
  m.mins = {};
  m.maxs = {};
  m.water_type = 0;
  m.water_level = 0;
  m.xy_speed = 0;

  const int32_t final_time = m.cmd.server_time;
  if (final_time < ps.command_time) return;
  if (final_time > ps.command_time + 1000) ps.command_time = final_time - 1000;
  ps.move_frame_count = (ps.move_frame_count + 1) & ((1 << kQ3MoveFrameBits) - 1);

  while (ps.command_time != final_time) {
    int32_t msec = final_time - ps.command_time;
    const int32_t cap = m.fixed_msec > 0 ? m.fixed_msec : 66;
    if (msec > cap) msec = cap;
    m.cmd.server_time = ps.command_time + msec;
    step(ps, m, world);
    if (ps.move_flags & kQ3MfJumpHeld) m.cmd.up_move = 20;
  }
}

Q3World Q3BrushWorld::world() { return {tracer, brush_trace, brush_contents}; }

}  // namespace ge::classic
