// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (each release's numbers: the weapons, characters, powers and events the move reads, numbers the
// game fixes)
//
// RETURN TO CASTLE WOLFENSTEIN'S MOVE, THE COMMAND AND THE STEP'S ORDER (rtcw_move.hpp). A command
// is cut into steps; each step has three phases:
//   - THE COMMAND READ: the body's animation told what the player holds and does, the walk button
//     dropped for a wide wish, the talk, zoom and firing flags, a talking player's wishes taken;
//   - THE BODY: the view turned (the kit's turn, then multiplayer's mounted gun and the lean), the
//     axes, the jump's hold and the backward run, the special kinds (spectator, noclip, frozen),
//     then the water, the duck, the ground, the ladder, the timers, one way of moving
//     (rtcw_move_ways.cpp), the stamina;
//   - THE AFTERMATH: the ground and the water again, the weapon in the hands (rtcw_hands.hpp), the
//     footsteps and the splashes (rtcw_move_ground.cpp), the velocity snapped whole.
// A cast's look-ahead (a dummy move) is one step of the whole command with no clock clamp, no
// view, no timers and no aftermath.
//
// ge:summary Return to Castle Wolfenstein's move: the command cut into steps, each step's order
// ge:keywords rtcw rtcw-move command step-order view lean mounted-gun duck sprint stamina zoom
// ge:keywords firing-flag talk water-level release-numbers dummy-move
// ge:skill classic shooter move
// ge:test tests/rtcw_move_test.cpp
#include <cstdlib>

#include "core/libm/libm.hpp"
#include "gen3/body_move.hpp"
#include "move/lean_rule.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_internal.hpp"

namespace ge::classic {

namespace detail::rtcw_move {

namespace {

constexpr ReleaseNumbers kSingleNumbers{
    .exert_event = 126,
    .power_no_fatigue = 8,
    .pers_mounted = 14,
    .item_binoculars = 1,
    .venom = 8,
    .venom_full = -1,
    .panzerfaust = 7,
    .flamethrower = 9,
    .grenade = 6,
    .pineapple = 14,
    .dynamite = 22,
    .dynamite_two = -1,
    .sniper_rifle = 15,
    .snooper_scope = 16,
    .fg42_scope = 17,
    .heinrich = 16,
    .super_soldier = 11,
    .proto_soldier = 13,
    .helga = 15,
    .fem_zombie = -1,
    .weapon_binoculars = -1,
    .firing_state = 8,
    .jump_wait_ms = 500,
    .lean_in_ms = 280,
    .lean_out_ms = 350,
    .lean_mins = {-12, -12, -6},
    .lean_maxs = {12, 12, 10},
};

constexpr ReleaseNumbers kMultiNumbers{
    .exert_event = 128,
    .power_no_fatigue = 11,
    .pers_mounted = 12,
    .item_binoculars = 6,
    .venom = 8,
    .venom_full = 21,
    .panzerfaust = 7,
    .flamethrower = 9,
    .grenade = 6,
    .pineapple = 17,
    .dynamite = 32,
    .dynamite_two = 33,
    .sniper_rifle = 19,
    .snooper_scope = 20,
    .fg42_scope = -1,
    .heinrich = 20,
    .super_soldier = 14,
    .proto_soldier = 16,
    .helga = 19,
    .fem_zombie = 5,
    .weapon_binoculars = 46,
    .firing_state = 6,
    .jump_wait_ms = 850,
    .lean_in_ms = 200,
    .lean_out_ms = 300,
    .lean_mins = {-8, -8, -7},
    .lean_maxs = {8, 8, 4},
};

}  // namespace

const ReleaseNumbers& numbers_of(RtcwRelease release) {
  return release == RtcwRelease::kMulti ? kMultiNumbers : kSingleNumbers;
}

}  // namespace detail::rtcw_move

namespace {

using namespace detail::rtcw_move;
namespace sh = ge::shooter;

constexpr int32_t kEfDummy = 0x1000000;
constexpr float kLeanMost = 28;
constexpr float kMountedTurn = 300;  // degrees a second

// PHASE ONE: THE COMMAND READ.

void tell_body(const Step& s) {
  const RtcwPlayerState& ps = s.ps;
  const bool zoomed = s.multi() && (ps.entity_flags & kEfZooming);
  s.condition(kRtcwCondWeapons, zoomed ? s.n.weapon_binoculars : ps.weapon);
  s.condition(kRtcwCondMounted, (ps.entity_flags & kEfMountedGun) ? 1 : 0);
  s.condition(kRtcwCondUnderhand, ps.view_angles[0] > 0 ? 1 : 0);
  if (!s.multi()) s.condition(kRtcwCondLeaning, ps.lean > 0 ? 1 : ps.lean < 0 ? 2 : 0);
  if (static_cast<float>(ps.view_height) == ps.crouch_view_height)
    s.ps.entity_flags |= kEfCrouching;
  else
    s.ps.entity_flags &= ~kEfCrouching;
  s.condition(kRtcwCondFiring, (s.m.cmd.buttons & kRtcwButtonAttack) ? 1 : 0);
}

// Binoculars held up: an item the player carries, never over a scope or a mounted gun, and put
// down while a grenade's fuse burns.
bool zoomed_in(const Step& s) {
  const RtcwPlayerState& ps = s.ps;
  const ReleaseNumbers& n = s.n;
  if (!(s.m.cmd.weapon_buttons & kRtcwWeaponZoom)) return false;
  if (s.multi() && ps.stats[kRtcwStatHealth] < 0) return false;
  if (!(ps.stats[kRtcwStatKeys] & (1 << n.item_binoculars))) return false;
  const bool fuse_burning =
      one_of(ps.weapon, {n.grenade, n.pineapple, n.dynamite, n.dynamite_two}) &&
      ps.grenade_time_left > 0;
  const bool scoped = one_of(ps.weapon, {n.sniper_rifle, n.snooper_scope, n.fg42_scope});
  return !scoped && !(ps.entity_flags & kEfMountedGun) && !fuse_burning;
}

// The trigger held on a weapon that has something to fire (multiplayer: a ready weapon, upright,
// not zoomed, not talking).
bool firing(const Step& s) {
  const RtcwPlayerState& ps = s.ps;
  const RtcwCommand& cmd = s.m.cmd;
  if ((ps.move_flags & kRtcwFlagRespawned) || ps.move_type == kRtcwMoveIntermission) return false;
  if (!(cmd.buttons & kRtcwButtonAttack)) return false;
  if (rtcw_left_to_fire(ps, s.m, s.rules) == 0) return false;
  if (!s.multi()) return !(cmd.weapon_buttons & kRtcwWeaponZoom);
  const bool ready = ps.weapon_state == 0 || ps.weapon_state == s.n.firing_state;
  return !(ps.entity_flags & kEfZooming) && ps.lean == 0 && ready &&
         !(cmd.buttons & kRtcwButtonTalk);
}

void read_command(Step& s) {
  RtcwPlayerState& ps = s.ps;
  RtcwCommand& cmd = s.m.cmd;
  if (!s.dummy) tell_body(s);
  s.m.touch_count = 0;
  s.m.water_type = 0;
  s.m.water_level = 0;
  if (ps.stats[kRtcwStatHealth] <= 0) s.m.trace_mask &= ~kRtcwBody;  // a corpse falls through
  const bool wide = std::abs(cmd.forward_move) > 64 || std::abs(cmd.right_move) > 64;
  if (wide && (s.multi() || !s.cast())) cmd.buttons &= ~kRtcwButtonWalking;
  if (!s.dummy) {
    if (!s.cast() && (cmd.buttons & kRtcwButtonTalk))
      ps.entity_flags |= kEfTalk;
    else
      ps.entity_flags &= ~kEfTalk;
  }
  ps.entity_flags &= ~(kEfFiring | kEfZooming);
  if (zoomed_in(s)) ps.entity_flags |= kEfZooming;
  if (firing(s)) ps.entity_flags |= kEfFiring;
  if (ps.stats[kRtcwStatHealth] > 0 &&
      !(cmd.buttons & (kRtcwButtonAttack | kRtcwButtonUseHoldable)))
    ps.move_flags &= ~kRtcwFlagRespawned;
  if (cmd.buttons & kRtcwButtonTalk) {  // a player typing stands still
    cmd.buttons = kRtcwButtonTalk;
    cmd.weapon_buttons = 0;
    cmd.forward_move = cmd.right_move = cmd.up_move = 0;
  }
}

// PHASE TWO: THE BODY.

// Multiplayer's mounted gun turns at most so fast and stays within its arcs; a view held back
// moves the delta, so the view stays where the gun stops.
void hold_to_gun(Step& s, float old_yaw) {
  RtcwPlayerState& ps = s.ps;
  const RtcwMountedGun& gun = s.m.gun;
  const int32_t* cmd = s.m.cmd.angles;
  const auto set = [&](int axis, float to) {
    ps.view_angles[axis] = to;
    ps.delta_angles[axis] = rtcw_angle_to_short(to) - cmd[axis];
  };
  float yaw = ps.view_angles[1];
  if (yaw - old_yaw > 180) yaw -= 360;
  if (yaw - old_yaw < -180) yaw += 360;
  const float most = kMountedTurn * s.seconds;
  if (yaw > old_yaw && yaw - old_yaw > most) set(1, old_yaw + most);
  if (old_yaw > yaw && old_yaw - yaw > most) set(1, old_yaw - most);

  const float up_most = gun.vertical_arc / 2;
  const float pitch_off = half_turn(ps.view_angles[0] - gun.center[0]);
  if (pitch_off > up_most)
    set(0, half_turn(gun.center[0] + up_most));
  else if (pitch_off < -gun.vertical_arc)
    set(0, half_turn(gun.center[0] - gun.vertical_arc));
  const float yaw_off = half_turn(ps.view_angles[1] - gun.center[1]);
  if (yaw_off > gun.horizontal_arc)
    set(1, half_turn(gun.center[1] + gun.horizontal_arc));
  else if (yaw_off < -gun.horizontal_arc)
    set(1, half_turn(gun.center[1] - gun.horizontal_arc));
}

// The lean round a corner, by the shared rule (move/lean_rule.hpp): the lean buttons count for one
// standing still with his hands free, each release has its own times and its own box swept at the
// eyes, and a leaning player does not sidestep.
void lean(Step& s) {
  RtcwPlayerState& ps = s.ps;
  RtcwCommand& cmd = s.m.cmd;
  const ReleaseNumbers& n = s.n;
  if (s.cast()) return;
  int way = 0;
  if ((cmd.weapon_buttons & (kRtcwWeaponLeanLeft | kRtcwWeaponLeanRight)) &&
      cmd.forward_move == 0 && cmd.up_move <= 0)
    way = ((cmd.weapon_buttons & kRtcwWeaponLeanRight) ? 1 : 0) -
          ((cmd.weapon_buttons & kRtcwWeaponLeanLeft) ? 1 : 0);
  const int32_t held = s.multi() ? kEfMountedGun | kEfFiring : kEfMelee | kEfMountedGun | kEfFiring;
  if (ps.entity_flags & held) way = 0;
  if (s.multi() && ps.weapon_state == n.firing_state &&
      one_of(ps.weapon, {n.dynamite, n.dynamite_two}))
    way = 0;

  // The share of the way to the leaned eye that a box swept there gets.
  const auto free_share = [&](float lean) {
    Vec3f eye = vec(ps.origin);
    eye.z += static_cast<float>(ps.view_height);
    Vec3f side;
    if (s.multi()) {  // the head tips with the lean
      float tipped[3] = {ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
      tipped[2] += lean / 2.0f;
      side = ge::gen3::view_axes(tipped).right;
    } else {  // level, dipping a little toward the lean
      side = ge::gen3::view_axes(ps.view_angles).right;
      sh::normalize(side);
      side.z = lean < 0 ? 0.25f : -0.25f;
    }
    const Vec3f to = sh::mad(eye, lean, side);
    return s.world
        .trace(s.world.ctx, eye, n.lean_mins, n.lean_maxs, to, ps.client, kRtcwMaskPlayerSolid)
        .fraction;
  };
  const auto msec = static_cast<float>(s.msec);
  ps.lean = ge::move::lean_moved(ps.lean, way, msec / n.lean_in_ms * kLeanMost,
                                 msec / n.lean_out_ms * kLeanMost, kLeanMost, free_share);
  if (ps.lean != 0) cmd.right_move = 0;
}

void turn_view(Step& s) {
  RtcwPlayerState& ps = s.ps;
  const bool alive = ps.move_type == kRtcwMoveSpectator || ps.stats[kRtcwStatHealth] > 0;
  if (s.multi()) {
    if (ps.move_type == kRtcwMoveIntermission || (ps.move_flags & kRtcwFlagTimeLoad)) return;
    if (!alive) {  // the dead face where they fell, once
      const auto yaw = static_cast<int16_t>(s.m.cmd.angles[1] + ps.delta_angles[1]);
      if (ps.stats[kRtcwStatDeadYaw] == kRtcwLooksAbout)
        ps.stats[kRtcwStatDeadYaw] = static_cast<int32_t>(yaw * (360.0 / 65536));
      return;
    }
  } else if (ps.move_type == kRtcwMoveFreeze || ps.move_type == kRtcwMoveIntermission || !alive) {
    return;
  }
  const float old_yaw = ps.view_angles[1];
  const ge::gen3::ViewTurn turn = ge::gen3::view_turn(s.m.cmd.angles, ps.delta_angles);
  for (int i = 0; i < 3; ++i) ps.view_angles[i] = turn.angles[i];
  if (s.multi() && (ps.entity_flags & kEfMountedGun)) hold_to_gun(s, old_yaw);
  lean(s);
}

// The box for the step and the eyes' height: crouched while down is held and after, until there
// is room to stand; the dead lie low, and single player's mounted gun is manned standing.
void duck(Step& s) {
  RtcwPlayerState& ps = s.ps;
  s.m.mins = vec(ps.mins);
  s.m.maxs = vec(ps.maxs);
  if (ps.move_type == kRtcwMoveDead) {
    ps.view_height = static_cast<int32_t>(ps.dead_view_height);
    return;
  }
  if (!s.multi() && (ps.entity_flags & kEfMountedGun)) {
    ps.view_height = static_cast<int32_t>(ps.stand_view_height);
    return;
  }
  const sh::BodyBoxes* body = s.m.body;
  if (body != nullptr && !body->crouches) ps.move_flags &= ~kRtcwFlagDucked;
  const bool may = body == nullptr ||
                   (body->crouches && (body->crouch_in_air || ps.ground_entity != kRtcwEntityNone));
  if (s.m.cmd.up_move < 0 && may) {
    ps.move_flags |= kRtcwFlagDucked;
  } else if (ps.move_flags & kRtcwFlagDucked) {
    const Vec3f at = vec(ps.origin);
    if (!s.trace(at, at).all_solid) ps.move_flags &= ~kRtcwFlagDucked;
  }
  const bool down = (ps.move_flags & kRtcwFlagDucked) != 0;
  s.m.maxs.z = down ? ps.crouch_max_z : ps.maxs[2];
  ps.view_height = static_cast<int32_t>(down ? ps.crouch_view_height : ps.stand_view_height);
}

void find_water(Step& s) {
  const ge::gen3::WaterDepth d =
      ge::gen3::water_depth(vec(s.ps.origin), s.ps.mins[2], s.ps.view_height, kRtcwMaskWater,
                            [&](Vec3f p) { return s.contents(p); });
  s.m.water_level = d.level;
  s.m.water_type = d.type;
  s.condition(kRtcwCondUnderwater, d.level > (s.multi() ? 2 : 1) ? 1 : 0);
}

void count_down(int32_t& timer, int32_t msec) {
  if (timer <= 0) return;
  timer -= msec;
  if (timer < 0) timer = 0;
}

void drop_timers(Step& s) {
  RtcwPlayerState& ps = s.ps;
  if (ps.move_time) {
    if (s.msec >= ps.move_time) {
      ps.move_flags &= ~kAllTimes;
      ps.move_time = 0;
    } else {
      ps.move_time -= s.msec;
    }
  }
  count_down(ps.legs_timer, s.msec);
  count_down(ps.torso_timer, s.msec);
  count_down(s.keep.weapon_anim_timer, s.msec);
}

// The stamina: sprinting with a wish drains it (a stamina power first), anything else rests it,
// faster once half rested and faster still standing; multiplayer's server rests it by time.
void sprint(Step& s) {
  RtcwPlayerState& ps = s.ps;
  const RtcwCommand& cmd = s.m.cmd;
  int32_t& power = ps.powerups[s.n.power_no_fatigue];
  const bool wish = cmd.forward_move != 0 || cmd.right_move != 0;
  const bool running = (cmd.buttons & kRtcwButtonSprint) && wish && s.worn_ground() == nullptr &&
                       !(ps.move_flags & kRtcwFlagDucked) && (s.multi() || s.m.water_level == 0);
  const float rest = 500 * s.seconds;
  const auto add = [&](float by) {
    ps.sprint_time = static_cast<int32_t>(static_cast<float>(ps.sprint_time) + by);
  };
  if (running) {
    if (power) {
      power -= 50;
      ps.sprint_time += 10;
      if (ps.sprint_time > kRtcwSprintFull) ps.sprint_time = kRtcwSprintFull;
      if (power < 0) power = 0;
    } else if (!s.multi()) {
      if (sh::length(vec(ps.velocity)) > 128) ps.sprint_time -= 50;
    } else if (!s.campaign()) {
      add(-(5000 * s.seconds));
    } else {
      ps.sprint_time -= 50;
    }
    if (ps.sprint_time < 0) ps.sprint_time = 0;
    if (!s.keep.sprint_exert_time) s.keep.sprint_exert_time = 1;
    return;
  }
  if (!s.multi()) {
    add(rest);
    if (ps.sprint_time > 5000 || power) add(rest);
    if (!wish) add(rest);
  } else if (power) {
    ps.sprint_time += 10;
  } else if (!s.campaign()) {
    add(rest);
    if (ps.sprint_time > 5000) add(rest);
  } else {
    ps.sprint_time += 5;
  }
  if (ps.sprint_time > kRtcwSprintFull) ps.sprint_time = kRtcwSprintFull;
  s.keep.sprint_exert_time = 0;
}

// A hook that holds draws him to it by the eyes, whatever he presses, slower over the last of the
// way; true when one does.
bool drawn_by_hook(Step& s) {
  constexpr float kNear = 64, kSag_s = 0.1f;  // of falling, taken off the rise
  RtcwPlayerState& ps = s.ps;
  const auto speed = static_cast<float>(ps.stats[kRtcwStatHookSpeed]);
  if (speed <= 0 || ps.move_type != kRtcwMoveNormal || ps.stats[kRtcwStatHealth] <= 0) return false;
  const int32_t* at = &ps.stats[kRtcwStatHookPoint];
  Vec3f way =
      Vec3f{static_cast<float>(at[0]), static_cast<float>(at[1]), static_cast<float>(at[2])} -
      vec(ps.origin) - Vec3f{0, 0, static_cast<float>(ps.view_height)};
  const float off = sh::normalize(way);
  way = way * (speed * std::min(off / kNear, 1.0f));
  way.z -= static_cast<float>(ps.gravity) * kSag_s;
  put(ps.velocity, way);
  s.walking = s.ground_plane = false;
  ps.ground_entity = kRtcwEntityNone;
  return true;
}

// The one way of moving this step.
void move_one_way(Step& s) {
  const RtcwPlayerState& ps = s.ps;
  if (drawn_by_hook(s)) return air_move(s);
  if (!s.multi() && ps.powerups[kPowerFlight])
    fly_move(s);
  else if (s.ladder)
    ladder_move(s);
  else if (ps.move_flags & kRtcwFlagTimeWaterJump)
    water_jump_move(s);
  else if (s.m.water_level > 1)
    water_move(s);
  else if (s.walking)
    walk_move(s);
  else
    air_move(s);
}

// False: the step ends here (a spectator, noclip, a frozen player).
bool special_kinds(Step& s) {
  const int32_t type = s.ps.move_type;
  if (type == kRtcwMoveSpectator || (!s.multi() && (s.ps.move_flags & kRtcwFlagLimbo))) {
    duck(s);
    fly_move(s);
    drop_timers(s);
    return false;
  }
  if (type == kRtcwMoveNoclip) {
    noclip_move(s);
    drop_timers(s);
    return false;
  }
  return type != kRtcwMoveFreeze && type != kRtcwMoveIntermission;
}

// True: the step goes on to its aftermath.
bool move_body(Step& s) {
  RtcwPlayerState& ps = s.ps;
  RtcwCommand& cmd = s.m.cmd;
  if (!s.dummy && !(ps.move_flags & kRtcwFlagLimbo)) turn_view(s);
  const sh::ViewAxes axes = ge::gen3::view_axes(ps.view_angles);
  s.forward = axes.forward;
  s.right = axes.right;
  s.up = axes.up;
  if (cmd.up_move < 10) ps.move_flags &= ~kRtcwFlagJumpHeld;
  if (cmd.forward_move < 0)
    ps.move_flags |= kRtcwFlagBackwardsRun;
  else if (cmd.forward_move > 0 || cmd.right_move != 0)
    ps.move_flags &= ~kRtcwFlagBackwardsRun;
  const int32_t held = kRtcwFlagLimbo | (s.multi() ? kRtcwFlagTimeLoad : 0);
  if (ps.move_type >= kRtcwMoveDead || (ps.move_flags & held))
    cmd.forward_move = cmd.right_move = cmd.up_move = 0;
  if (!special_kinds(s)) return false;

  find_water(s);
  s.previous_water_level = s.m.water_level;
  duck(s);
  find_ground(s);
  if (ps.move_type == kRtcwMoveDead) dead_move(s);
  check_ladder(s);
  if (!s.dummy) drop_timers(s);
  move_one_way(s);
  sprint(s);
  return true;
}

// PHASE THREE: THE AFTERMATH.

void aftermath(Step& s) {
  find_ground(s);
  find_water(s);
  if (s.dummy) return;
  rtcw_hands_step(s.ps, s.keep, s.m, s.rules, s.m.anim, s.msec, s.m.water_level);
  // Multiplayer's hands, once past their gates and off any mounted gun, forget the water's kind.
  const RtcwPlayerState& ps = s.ps;
  if (s.multi() && !(ps.move_flags & kRtcwFlagRespawned) &&
      ps.persistant[kPersTeam] != kTeamSpectator && ps.stats[kRtcwStatHealth] > 0 &&
      ps.persistant[s.n.pers_mounted] == 0)
    s.m.water_type = 0;
  footsteps(s);
  water_events(s);
  float* v = s.ps.velocity;
  for (int i = 0; i < 3; ++i) v[i] = ge::gen3::snap_whole(v[i]);
}

void run_step(RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwMove& m, const RtcwWorld& world,
              const RtcwMoveRules& rules, bool dummy) {
  Step s{ps, keep, m, world, rules, numbers_of(rules.release)};
  s.dummy = dummy;
  read_command(s);
  int32_t msec = m.cmd.server_time - ps.command_time;
  if (!dummy) msec = msec < 1 ? 1 : msec > 200 ? 200 : msec;
  s.msec = msec;
  s.seconds = static_cast<float>(msec * 0.001);
  ps.command_time = m.cmd.server_time;
  s.previous_origin = vec(ps.origin);
  s.previous_velocity = vec(ps.velocity);
  if (move_body(s)) aftermath(s);
}

}  // namespace

void rtcw_move(RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwMove& m, const RtcwWorld& world,
               const RtcwMoveRules& rules) {
  if (ps.entity_flags & kEfDummy) {
    run_step(ps, keep, m, world, rules, true);
    return;
  }
  const bool multi = rules.release == RtcwRelease::kMulti;
  if (!multi && (ps.move_flags & kRtcwFlagIgnoreInput)) {  // a scripted scene
    m.cmd.forward_move = m.cmd.right_move = m.cmd.up_move = 0;
    m.cmd.buttons = m.cmd.weapon_buttons = 0;
    m.cmd.kick = 0;
  }
  const int32_t final_time = m.cmd.server_time;
  if (final_time < ps.command_time) return;  // older than the state
  if (final_time > ps.command_time + 1000) ps.command_time = final_time - 1000;
  if (!multi && (ps.move_flags & kRtcwFlagTimeLoad) && final_time - ps.command_time > 50)
    ps.command_time = final_time - 50;  // a saved game just loaded moves one short step
  keep.move_frame_count = (keep.move_frame_count + 1) & 63;
  rtcw_aim_spread(ps, keep, m, rules);
  const int32_t longest = m.fixed_msec > 0 ? m.fixed_msec : 66;
  while (ps.command_time != final_time) {
    const int32_t left = final_time - ps.command_time;
    m.cmd.server_time = ps.command_time + (left > longest ? longest : left);
    run_step(ps, keep, m, world, rules, false);
    if (ps.move_flags & kRtcwFlagJumpHeld) m.cmd.up_move = 20;
  }
}

}  // namespace ge::classic
