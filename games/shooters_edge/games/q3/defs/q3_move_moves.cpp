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
#include "shooters_edge/games/q3/defs/q3_move_internal.hpp"

namespace ge::classic {

using namespace detail::q3_move;

namespace detail::q3_move {

// Ground, water and flight friction on the velocity (the kit's, gen3/body_move.hpp): on the
// ground a speed under the feel's stop speed slows as if it were that fast, so a player stops;
// the flight power and a spectator slow by their own rates besides.
void friction(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  const Q3Feel& feel = s.m.feel;
  ge::gen3::Friction f;
  f.walking = s.walking;
  f.ground = s.m.water_level <= 1 && s.walking && !(s.ground.surface_flags & kQ3SurfSlick) &&
             !(ps.move_flags & kQ3MfTimeKnockback);
  f.friction = feel.friction;
  f.stop_speed = feel.stop_speed;
  f.water_level = s.m.water_level;
  f.water_friction = feel.water_friction;
  if (ps.powerups[kQ3PowerFlight]) f.extra[f.extra_count++] = kQ3FlightFriction;
  if (ps.move_type == kQ3MoveSpectator) f.extra[f.extra_count++] = kQ3SpectatorFriction;
  f.seconds = s.seconds;
  q3_put(ps.velocity, ge::gen3::apply_friction(q3_vec(ps.velocity), f));
}

Wish wish_of(Vec3f velocity) { return ge::gen3::move_wish(velocity); }

// The wish's pull and the air's (the kit's): only the velocity's part along the wish is
// measured, so a wish held to the side of a fast velocity keeps adding: the strafe jump.
void pull(Q3Step& s, const Wish& wish, float accel) {
  q3_put(s.ps.velocity, ge::gen3::pull(q3_vec(s.ps.velocity), wish, accel, s.seconds));
}

void air_pull(Q3Step& s, const Wish& wish) {
  const Q3Feel& feel = s.m.feel;
  q3_put(s.ps.velocity, ge::gen3::air_pull(q3_vec(s.ps.velocity), wish, feel.air_accelerate,
                                           feel.air_wish_cap, s.seconds));
}

// What a command's three wishes are worth in speed (the kit's): a diagonal runs no faster.
float command_scale(const Q3PlayerState& ps, const Q3Command& cmd) {
  return ge::gen3::command_scale(ps.speed, cmd.forward_move, cmd.right_move, cmd.up_move);
}

// Which of eight ways the wish runs against the view, for the legs' turn (the kit's).
void set_movement_dir(Q3Step& s) {
  s.ps.movement_dir =
      ge::gen3::move_way(s.ps.movement_dir, s.m.cmd.right_move, s.m.cmd.forward_move);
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
  if (!ge::gen3::bank_ahead(q3_vec(ps.origin), s.forward, kQ3Solid, [&s](Vec3f spot) {
        return s.world.contents(s.world.ctx, spot, s.ps.client);
      }))
    return false;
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
  return ge::gen3::wish_3d(s.forward, s.right, scale, static_cast<float>(s.m.cmd.forward_move),
                           static_cast<float>(s.m.cmd.right_move),
                           static_cast<float>(s.m.cmd.up_move));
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
  if (s.ground_plane && sh::dot(q3_vec(ps.velocity), s.ground.normal) < 0)
    q3_put(ps.velocity, ge::gen3::along_plane(q3_vec(ps.velocity), s.ground.normal, kQ3Overclip));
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
  Wish wish = wish_of(ge::gen3::flat_wish(s.forward, s.right, fmove, smove));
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
  ge::gen3::Friction rungs;  // the ground's brakes, the climb counted as speed
  rungs.ground = true;
  rungs.friction = s.m.feel.friction;
  rungs.stop_speed = s.m.feel.stop_speed;
  rungs.seconds = s.seconds;
  q3_put(ps.velocity, ge::gen3::apply_friction(q3_vec(ps.velocity), rungs));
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

// The grapple's pull: toward the hook, 16 short of it along the view, at 800, or at
// the speed the player state names for another game's hook (slower within 100).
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
    vel = vel * (ps.stats[kQ3StatHookSpeed] > 0 ? static_cast<float>(ps.stats[kQ3StatHookSpeed])
                                                : 800.0f);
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
  Wish wish = wish_of(
      ge::gen3::ground_wish(s.forward, s.right, s.ground.normal, kQ3Overclip, fmove, smove));
  wish.speed *= scale;

  if (ps.move_flags & kQ3MfDucked)
    ge::gen3::cap_wish(wish, static_cast<float>(ps.speed) * kQ3DuckScale);
  // Wading: slower by the depth, down to the swimmer's share at the eyes.
  if (s.m.water_level)
    ge::gen3::cap_wish(wish, static_cast<float>(ps.speed) *
                                 ge::gen3::wade_scale(s.m.water_level, s.m.feel.swim_scale));

  // On a slick surface, or just knocked back, the ground holds no better than the air.
  const bool loose =
      (s.ground.surface_flags & kQ3SurfSlick) || (ps.move_flags & kQ3MfTimeKnockback);
  pull(s, wish, loose ? kQ3AirAccelerate : s.m.feel.accelerate);
  if (loose) ps.velocity[2] -= static_cast<float>(ps.gravity) * s.seconds;

  // Along the ground plane at the speed it had, so a slope neither slows nor speeds it.
  q3_put(ps.velocity, ge::gen3::along_plane(q3_vec(ps.velocity), s.ground.normal, kQ3Overclip));

  if (ps.velocity[0] == 0 && ps.velocity[1] == 0) return;  // standing still
  q3_carry(s, sh::CollideMedium::ground, false);
}

// A corpse on the ground slows by 20 a step.
void dead_move(Q3Step& s) {
  if (s.walking) q3_put(s.ps.velocity, ge::gen3::corpse_slow(q3_vec(s.ps.velocity)));
}

void noclip_move(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  ps.view_height = kQ3ViewStand;

  ge::gen3::Friction drift;  // half again the ground's, stopping wholly
  drift.ground = true;
  drift.friction = kQ3Friction * 1.5f;
  drift.stop_speed = kQ3StopSpeed;
  drift.stop_all = true;
  drift.seconds = s.seconds;
  q3_put(ps.velocity, ge::gen3::apply_friction(q3_vec(ps.velocity), drift));

  const float scale = command_scale(ps, s.m.cmd);
  const auto fmove = static_cast<float>(s.m.cmd.forward_move);
  const auto smove = static_cast<float>(s.m.cmd.right_move);
  Wish wish = wish_of(
      ge::gen3::wish_3d(s.forward, s.right, 1, fmove, smove, static_cast<float>(s.m.cmd.up_move)));
  wish.speed *= scale;
  pull(s, wish, kQ3Accelerate);
  q3_put(ps.origin, sh::mad(q3_vec(ps.origin), s.seconds, q3_vec(ps.velocity)));
}

}  // namespace detail::q3_move

}  // namespace ge::classic
