// RETURN TO CASTLE WOLFENSTEIN'S WAYS OF MOVING (rtcw_move_internal.hpp): walking, falling,
// swimming, the jump out of water, flying, noclip, the ladder, a corpse sliding to rest, and what
// they share: friction, the command's worth, the pull toward the wish, the jump and the way the
// legs face.
//
// The kit's move core (gen3/body_move.hpp) gives friction, the wishes and the slope's keep. The
// game keeps four things of its own:
//   - the pull on the ground is divided by the body's grip (`friction`, 1 for a player, less for
//     a heavy cast), in double, and capped again;
//   - the command's worth is the run or sprint scale of a speed over a double-precision length,
//     with a cast's wishes held to half and a heavy weapon's halved off the campaign;
//   - single player keeps a walker's speed along a slope only when the slope does not turn it
//     back; multiplayer always keeps it;
//   - the legs face the way the body moved over the step, not the way it wished, within 75
//     degrees of the view.
//
// ge:summary Return to Castle Wolfenstein's ways of moving: walk, air, water, fly, noclip, ladder
// ge:keywords rtcw rtcw-move walk-move air-move water-move fly-move noclip ladder-move jump
// ge:keywords stamina grip command-scale movement-dir water-jump corpse
// ge:skill classic shooter move
// ge:test tests/rtcw_move_test.cpp
#include <algorithm>
#include <cstdlib>
#include <initializer_list>

#include "core/libm/libm.hpp"
#include "gen3/body_move.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move_internal.hpp"

namespace ge::classic::detail::rtcw_move {

namespace sh = ge::shooter;
namespace g3 = ge::gen3;

namespace {

constexpr float kPi = 3.14159265358979323846f;

Vec3f velocity_of(const Step& s) { return vec(s.ps.velocity); }
void set_velocity(Step& s, Vec3f v) { put(s.ps.velocity, v); }

// The pull toward the wish, on the ground divided by the body's grip.
void pull(Step& s, const g3::MoveWish& wish, float accel) {
  Vec3f v = velocity_of(s);
  const float room = wish.speed - sh::dot(v, wish.dir);
  if (room <= 0) return;
  float gain = accel * s.seconds * wish.speed;
  if (gain > room) gain = room;
  if (s.ps.ground_entity != kRtcwEntityNone)
    gain =
        static_cast<float>(static_cast<double>(gain) * (1.0 / static_cast<double>(s.ps.friction)));
  if (gain > room) gain = room;
  set_velocity(s, v + wish.dir * gain);
}

// The yaw a direction points along, in degrees within one turn; straight up or down is none.
constexpr float kWholeTurn = 360;
float yaw_of(Vec3f dir) {
  if (dir.x == 0) {
    if (dir.y == 0) return 0;
    return dir.y > 0 ? kWholeTurn / 4 : kWholeTurn * 3 / 4;
  }
  const double radians = core::libm::atan2(dir.y, dir.x);
  const auto yaw = static_cast<float>(radians * (kWholeTurn / 2) / static_cast<double>(kPi));
  return yaw < 0 ? yaw + kWholeTurn : yaw;
}

// The legs face the way the body went this step, within 75 degrees of the view (backward runs
// measured from behind); a body standing or barely moving faces the view.
void face_legs(Step& s) {
  RtcwPlayerState& ps = s.ps;
  const RtcwCommand& cmd = s.m.cmd;
  const Vec3f moved = vec(ps.origin) - s.previous_origin;
  const bool wish = cmd.forward_move != 0 || cmd.right_move != 0;
  const float speed = wish && ps.ground_entity != kRtcwEntityNone ? sh::length(moved) : 0;
  if (speed == 0 || !(speed > s.seconds * 5)) {
    ps.movement_dir = 0;
    return;
  }
  Vec3f dir = moved;
  sh::normalize(dir);
  auto turn = static_cast<int32_t>(half_turn(yaw_of(dir) - ps.view_angles[1]));
  if (cmd.forward_move < 0) turn = static_cast<int32_t>(half_turn(static_cast<float>(turn + 180)));
  if (std::abs(turn) > 75) turn = turn > 0 ? 75 : -75;
  ps.movement_dir = turn;  // within a byte's range already
}

// A jump off the ground: not too soon after the last (single player always, multiplayer off the
// campaign), not before the buttons came up after a respawn, never on a held jump.
bool jump(Step& s) {
  RtcwPlayerState& ps = s.ps;
  RtcwCommand& cmd = s.m.cmd;
  const bool timed = !s.multi() || !s.campaign();
  if (timed && cmd.server_time - s.keep.jump_time < s.n.jump_wait_ms) return false;
  if (ps.move_flags & kRtcwFlagRespawned) return false;
  if (cmd.up_move < 10) return false;
  if (ps.move_flags & kRtcwFlagJumpHeld) {
    cmd.up_move = 0;
    return false;
  }
  s.ground_plane = s.walking = false;
  ps.move_flags |= kRtcwFlagJumpHeld;
  ps.ground_entity = kRtcwEntityNone;
  ps.velocity[2] = kJumpVelocity;
  s.event(kEvJump);
  jump_animation(s, true);
  return true;
}

// What a jump costs: single player's campaign takes a stamina power first, then the stamina,
// and starts the wait; away from the campaign each release takes a flat sum.
void pay_for_jump(Step& s, bool swam) {
  RtcwPlayerState& ps = s.ps;
  const auto take = [&](int32_t amount) {
    ps.sprint_time -= amount;
    if (ps.sprint_time < 0) ps.sprint_time = 0;
  };
  if (s.multi()) {
    if (s.campaign()) return;
    s.keep.jump_time = s.m.cmd.server_time;
    take(2500);
    return;
  }
  if (swam) return;
  if (!s.campaign()) {
    take(2500);
    return;
  }
  s.keep.jump_time = s.m.cmd.server_time;
  int32_t cost = 2000;
  int32_t& power = ps.powerups[s.n.power_no_fatigue];
  if (power > cost) {
    power -= cost;
    cost = 0;
  } else if (power) {
    cost -= power;
    power = 0;
  }
  if (cost) take(cost);
}

bool slick_underfoot(const Step& s) {
  const int32_t flags = s.ground.surface_flags;
  if ((flags & kSurfSlick) || (s.ps.move_flags & kRtcwFlagTimeKnockback)) return true;
  return s.ps.stats[kRtcwStatHealth] <= 0 && s.cast() && (flags & kSurfMonsterSlick);
}

bool bank_to_climb(Step& s) {
  RtcwPlayerState& ps = s.ps;
  if (ps.move_time || s.m.water_level != 2) return false;
  if (!g3::bank_ahead(vec(ps.origin), s.forward, kRtcwSolid,
                      [&](Vec3f p) { return s.contents(p); }))
    return false;
  set_velocity(s, s.forward * 200);
  ps.velocity[2] = 350;
  ps.move_flags |= kRtcwFlagTimeWaterJump;
  ps.move_time = 2000;
  return true;
}

}  // namespace

void friction(Step& s) {
  const RtcwPlayerState& ps = s.ps;
  g3::Friction f;
  f.walking = s.walking;
  f.ground = s.m.water_level <= 1 && s.walking && !(s.ground.surface_flags & kSurfSlick) &&
             !(ps.move_flags & kRtcwFlagTimeKnockback);
  f.friction = kFriction;
  f.stop_speed = kStopSpeed;
  f.water_level = s.m.water_level;
  f.water_friction = s.m.water_type == kRtcwSlime ? kSlimeFriction : kWaterFriction;
  if (ps.powerups[kPowerFlight]) f.extra[f.extra_count++] = kFlightFriction;
  if (ps.move_type == kRtcwMoveSpectator) f.extra[f.extra_count++] = kSpectatorFriction;
  if (s.ladder && f.extra_count < 2) f.extra[f.extra_count++] = kLadderFriction;
  f.seconds = s.seconds;
  set_velocity(s, g3::apply_friction(velocity_of(s), f));
}

// What the speeds scale a wish by: sprinting or running, noclip's triple, and away from the
// campaign the heavy weapons carried at half (multiplayer's flamethrower at seven tenths).
float carried_speed(const Step& s, float scale) {
  const RtcwPlayerState& ps = s.ps;
  const bool sprinting = (s.m.cmd.buttons & kRtcwButtonSprint) && ps.sprint_time > 50;
  scale *= sprinting ? ps.sprint_speed_scale : ps.run_speed_scale;
  if (ps.move_type == kRtcwMoveNoclip) scale *= 3;
  if (s.campaign()) return scale;
  if (one_of(ps.weapon, {s.n.venom, s.n.panzerfaust, s.n.venom_full}))
    scale = static_cast<float>(scale * 0.5);
  if (s.multi() && ps.weapon == s.n.flamethrower) scale = static_cast<float>(scale * 0.7);
  return scale;
}

float command_scale(Step& s, RtcwCommand& cmd) {
  if (s.cast() && (s.multi() || !s.dummy)) {  // a cast walks its wishes at half, never backwards
    cmd.forward_move = std::max<int8_t>(cmd.forward_move, -64);
    cmd.right_move = std::clamp<int8_t>(cmd.right_move, -64, 64);
  }
  const int32_t f = wide(cmd.forward_move), r = wide(cmd.right_move), u = wide(cmd.up_move);
  const int32_t largest = std::max({std::abs(f), std::abs(r), std::abs(u)});
  if (largest == 0) return 0;
  const float total = sh::root_of(static_cast<float>(f * f + r * r + u * u));
  const float part = static_cast<float>(s.ps.speed) * static_cast<float>(largest);
  return carried_speed(s, static_cast<float>(static_cast<double>(part) / (127.0 * total)));
}

void walk_move(Step& s) {
  RtcwPlayerState& ps = s.ps;
  if (s.m.water_level > 2 && sh::dot(s.forward, s.ground.normal) > 0) {
    water_move(s);  // facing up out of deep water
    return;
  }
  if (jump(s)) {
    const bool swam = s.m.water_level > 1;
    if (swam)
      water_move(s);
    else
      air_move(s);
    pay_for_jump(s, swam);
    return;
  }
  friction(s);
  const auto fmove = static_cast<float>(s.m.cmd.forward_move);
  const auto smove = static_cast<float>(s.m.cmd.right_move);
  RtcwCommand cmd = s.m.cmd;
  const float scale = command_scale(s, cmd);
  g3::MoveWish wish =
      g3::move_wish(g3::ground_wish(s.forward, s.right, s.ground.normal, kOverclip, fmove, smove));
  wish.speed *= scale;
  const auto speed = static_cast<float>(ps.speed);
  if (ps.move_flags & kRtcwFlagDucked) g3::cap_wish(wish, speed * ps.crouch_speed_scale);
  if (s.m.water_level) {  // wading slows the walk toward the swim
    const float swim = s.m.water_type == kRtcwSlime ? kSlimeSwimScale : kSwimScale;
    auto depth = static_cast<float>(s.m.water_level / 3.0);
    depth = static_cast<float>(1.0 - (1.0 - static_cast<double>(swim)) * depth);
    g3::cap_wish(wish, speed * depth);
  }
  const bool slick = slick_underfoot(s);
  pull(s, wish, slick ? kAirAccelerate : kAccelerate);
  if (slick) ps.velocity[2] -= static_cast<float>(ps.gravity) * s.seconds;

  if (s.ground.surface_flags & kSurfSnow)
    ps.entity_flags |= kEfBreath;
  else
    ps.entity_flags &= ~kEfBreath;
  if (!s.multi() && (ps.entity_flags & kEfCigarette)) ps.entity_flags |= kEfBreath;

  const Vec3f v = velocity_of(s);
  if (s.multi()) {  // a body left with no speed across the ground keeps the clipped rest
    const Vec3f clipped = sh::q3_clip_velocity(v, s.ground.normal, kOverclip);
    set_velocity(s, clipped.x == 0 && clipped.y == 0
                        ? clipped
                        : g3::along_plane(v, s.ground.normal, kOverclip));
  } else {  // the speed is kept only along a slope that does not turn the body back
    const float was = sh::length(v);
    Vec3f along = sh::q3_clip_velocity(v, s.ground.normal, kOverclip);
    if (sh::dot(along, v) > 0) {
      sh::normalize(along);
      along = along * was;
    }
    set_velocity(s, along);
  }
  if (ps.velocity[0] == 0 && ps.velocity[1] == 0) return;
  carry(s, false);
  face_legs(s);
}

void air_move(Step& s) {
  friction(s);
  const auto fmove = static_cast<float>(s.m.cmd.forward_move);
  const auto smove = static_cast<float>(s.m.cmd.right_move);
  RtcwCommand cmd = s.m.cmd;
  const float scale = command_scale(s, cmd);
  g3::MoveWish wish = g3::move_wish(g3::flat_wish(s.forward, s.right, fmove, smove));
  wish.speed *= scale;
  pull(s, wish, kAirAccelerate);
  if (s.ground_plane)
    set_velocity(s, sh::q3_clip_velocity(velocity_of(s), s.ground.normal, kOverclip));
  carry(s, true);
  face_legs(s);
}

void water_jump_move(Step& s) {
  RtcwPlayerState& ps = s.ps;
  carry(s, true);
  ps.velocity[2] -= static_cast<float>(ps.gravity) * s.seconds;
  if (ps.velocity[2] < 0) {  // over the top: the leap is done
    ps.move_flags &= ~kAllTimes;
    ps.move_time = 0;
  }
}

void water_move(Step& s) {
  RtcwPlayerState& ps = s.ps;
  if (bank_to_climb(s)) {
    water_jump_move(s);
    return;
  }
  friction(s);
  const float scale = command_scale(s, s.m.cmd);
  const RtcwCommand& cmd = s.m.cmd;
  const Vec3f wished =
      scale == 0 ? Vec3f{0, 0, -60}  // a still swimmer sinks
                 : g3::wish_3d(s.forward, s.right, scale, static_cast<float>(cmd.forward_move),
                               static_cast<float>(cmd.right_move), static_cast<float>(cmd.up_move));
  g3::MoveWish wish = g3::move_wish(wished);
  const bool slime = s.m.water_type == kRtcwSlime;
  g3::cap_wish(wish, static_cast<float>(ps.speed) * (slime ? kSlimeSwimScale : kSwimScale));
  pull(s, wish, slime ? kSlimeAccelerate : kWaterAccelerate);
  if (s.ground_plane && sh::dot(velocity_of(s), s.ground.normal) < 0)  // up a slope, same speed
    set_velocity(s, g3::along_plane(velocity_of(s), s.ground.normal, kOverclip));
  carry(s, false, true);
}

void fly_move(Step& s) {
  friction(s);
  const float scale = !s.cast() || s.ladder ? command_scale(s, s.m.cmd) : 1.0f;
  const RtcwCommand& cmd = s.m.cmd;
  Vec3f wished{};
  if (scale != 0) {
    const auto f = static_cast<float>(cmd.forward_move);
    const auto r = static_cast<float>(cmd.right_move);
    const auto u = static_cast<float>(cmd.up_move);
    wished = g3::wish_3d(s.forward, s.right, scale, f, r, u);
    if (s.multi() && s.ps.ai_character == s.n.fem_zombie) {  // she flies along her own up
      wished = {scale * s.forward.x * f + scale * s.right.x * r,
                scale * s.forward.y * f + scale * s.right.y * r,
                scale * s.forward.z * f + scale * s.right.z * r};
      wished = {wished.x + scale * s.up.x * u, wished.y + scale * s.up.y * u,
                wished.z + scale * s.up.z * u};
    }
  }
  pull(s, g3::move_wish(wished), kFlyAccelerate);
  carry(s, false);
}

void noclip_move(Step& s) {
  RtcwPlayerState& ps = s.ps;
  ps.view_height = static_cast<int32_t>(kRtcwViewStand);
  g3::Friction f;
  f.ground = true;
  f.friction = static_cast<float>(kFriction * 1.5);
  f.stop_speed = kStopSpeed;
  f.stop_all = true;
  f.seconds = s.seconds;
  set_velocity(s, g3::apply_friction(velocity_of(s), f));
  const float scale = command_scale(s, s.m.cmd);
  const auto fmove = static_cast<float>(s.m.cmd.forward_move);
  const auto smove = static_cast<float>(s.m.cmd.right_move);
  Vec3f wished{s.forward.x * fmove + s.right.x * smove, s.forward.y * fmove + s.right.y * smove,
               s.forward.z * fmove + s.right.z * smove};
  wished.z += static_cast<float>(s.m.cmd.up_move);
  g3::MoveWish wish = g3::move_wish(wished);
  wish.speed *= scale;
  pull(s, wish, kAccelerate);
  put(ps.origin, sh::mad(vec(ps.origin), s.seconds, velocity_of(s)));
}

// How the view's pitch climbs: looking up climbs, looking down descends, full speed half way.
float climb_share(float look_up) {
  const auto share = static_cast<float>((static_cast<double>(look_up) + 0.5) * 2.5);
  return std::clamp(share, -1.0f, 1.0f);
}

// The wish on a ladder: forward climbs by the share (a cast at half the player's rate), a
// sidestep moves along the flattened right at half.
Vec3f ladder_wish(const Step& s, float share, float scale) {
  const RtcwCommand& cmd = s.m.cmd;
  Vec3f wished{};
  if (cmd.forward_move) {
    const double rate = s.cast() ? 0.5 : 0.9;
    wished.z = static_cast<float>(rate * share * scale * static_cast<float>(cmd.forward_move));
  }
  if (!cmd.right_move) return wished;
  const double aside = 0.5 * scale * static_cast<float>(cmd.right_move);
  for (int i = 0; i < 3; ++i)
    wished[i] = static_cast<float>(wished[i] + static_cast<double>(s.right[i]) * aside);
  return wished;
}

// Not climbing, the body's rise or fall dies away toward still by gravity's share of the step.
float toward_still(float speed, float by) {
  return speed > 0 ? std::max(speed - by, 0.0f) : std::min(speed + by, 0.0f);
}

void ladder_move(Step& s) {
  RtcwPlayerState& ps = s.ps;
  const float share = climb_share(s.forward.z);
  if (s.onto_ladder)  // drawn flat against the rungs
    for (int i = 0; i < 2; ++i) ps.velocity[i] = s.ladder_normal[i] * -200.0f;
  for (Vec3f* axis : {&s.forward, &s.right}) {
    axis->z = 0;
    sh::normalize(*axis);
  }
  const Vec3f wished = ladder_wish(s, share, command_scale(s, s.m.cmd));
  friction(s);
  pull(s, g3::move_wish(wished), kAccelerate);
  if (wished.z == 0)
    ps.velocity[2] = toward_still(ps.velocity[2], static_cast<float>(ps.gravity) * s.seconds);
  carry(s, false);
  ps.movement_dir = 0;
}

void dead_move(Step& s) {
  if (!s.walking) return;
  set_velocity(s, g3::corpse_slow(velocity_of(s)));
}

}  // namespace ge::classic::detail::rtcw_move
