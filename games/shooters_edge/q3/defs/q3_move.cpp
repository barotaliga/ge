// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// The body half of Quake III Arena's move, step by step (q3_move.hpp, q3_move_step.hpp): the
// water level, the duck, footsteps, the weapon's clock, the animations, the timers, the command
// heard and the step through the world.
// Precision: every operation is a 32-bit float one in the order written, an integer in a float
// expression first made a float. A double enters in three places only, each result rounded to
// float at once: a square root (of a float), and the view's sines and cosines (of a float angle
// in radians, the degrees times a float 2 pi / 360).
//
// ge:summary Quake III Arena's move's body half: duck, water level, footsteps, weapon, the step
// ge:keywords q3 q3-move duck water-level crash-land weapon-clock holdable
// ge:keywords footsteps bob-cycle animations timers fixed-step
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#include "shooters_edge/q3/defs/q3_move_internal.hpp"

namespace ge::classic {

using namespace detail::q3_move;

namespace detail::q3_move {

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

  // The body's boxes: the game's own, or another game's (the server's `sv_body`).
  const ge::shooter::BodyBoxes& body = m.body != nullptr ? *m.body : ge::shooter::kQ3Body;
  m.mins = {-body.half, -body.half, body.bottom};
  m.maxs.x = body.half;
  m.maxs.y = body.half;
  if (ps.move_type == kQ3MoveDead) {
    m.maxs.z = body.dead_top;
    ps.view_height = kQ3ViewDead;
    return;
  }
  if (m.cmd.up_move < 0 && body.crouches) {
    ps.move_flags |= kQ3MfDucked;
  } else if (ps.move_flags & kQ3MfDucked) {
    m.maxs.z = body.stand_top;  // stand where the standing box fits
    const Vec3f org = q3_vec(ps.origin);
    const Q3Trace tr = s.trace(org, org);
    if (!tr.all_solid) ps.move_flags &= ~kQ3MfDucked;
  }
  if (ps.move_flags & kQ3MfDucked) {
    m.maxs.z = body.crouch_top;
    ps.view_height = kQ3ViewDucked;
  } else {
    m.maxs.z = body.stand_top;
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

}  // namespace detail::q3_move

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
