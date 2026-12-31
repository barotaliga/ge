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

#include "gen3/body_move.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_internal.hpp"

namespace ge::classic::detail::rtcw_move {

namespace sh = ge::shooter;
namespace g3 = ge::gen3;

namespace {

Vec3f velocity_of(const Step& s) { return vec(s.ps.velocity); }
void set_velocity(Step& s, Vec3f v) { put(s.ps.velocity, v); }

// The pull toward the wish, on the ground divided by the body's grip.
void pull(Step& s, const g3::MoveWish& wish, float accel) {
  set_velocity(s, g3::grip_pull(velocity_of(s), wish, accel, s.seconds,
                                s.ps.ground_entity != kRtcwEntityNone, s.ps.friction));
}

// The pull in the air, which another game's may hold against a shorter wish.
void pull_in_air(Step& s, const g3::MoveWish& wish) {
  const RtcwWornMove* worn = s.worn();
  if (worn == nullptr) return pull(s, wish, kAirAccelerate);
  set_velocity(s, g3::air_pull(velocity_of(s), wish, worn->air_pull, worn->air_wish, s.seconds));
}

// A crouched body's wish, held to what its box lets it.
void hold_crouched(const Step& s, g3::MoveWish& wish) {
  if ((s.ps.move_flags & kRtcwFlagDucked) == 0) return;
  g3::cap_wish(
      wish, rtcw_crouched_speed(s.m.body, static_cast<float>(s.ps.speed), s.ps.crouch_speed_scale));
}
bool crouched_everywhere(const Step& s) {
  return s.m.body != nullptr && s.m.body->crouch_speed_in_air;
}

// What water does to a swimmer: slime holds him more, under another game's movement no more.
struct Swim {
  float share, friction, pull;
};
Swim swim_of(const Step& s) {
  if (const RtcwWornMove* worn = s.worn(); worn != nullptr)
    return {worn->swim_share, worn->water_friction, worn->water_pull};
  if (s.m.water_type == kRtcwSlime) return {kSlimeSwimScale, kSlimeFriction, kSlimeAccelerate};
  return {kSwimScale, kWaterFriction, kWaterAccelerate};
}

// The legs face the way the body went this step, within 75 degrees of the view (backward runs
// measured from behind); a body standing or barely moving faces the view.
void face_legs(Step& s) {
  RtcwPlayerState& ps = s.ps;
  const RtcwCommand& cmd = s.m.cmd;
  ps.movement_dir =
      g3::legs_turn(vec(ps.origin) - s.previous_origin, s.seconds, ps.view_angles[1],
                    cmd.forward_move, cmd.right_move, ps.ground_entity != kRtcwEntityNone);
}

// What a press of the jump key comes to.
enum class Press : uint8_t { nothing, dropped, leaps };

// A jump off the ground: not too soon after the last (single player always, multiplayer off the
// campaign), not before the buttons came up after a respawn, never on a held jump. Under another
// game's movement there is no wait but that game's pause after a landing.
Press jump_press(const Step& s) {
  const RtcwCommand& cmd = s.m.cmd;
  const RtcwWornMove* worn = s.worn();
  const int32_t flags = s.ps.move_flags;
  const bool timed = worn == nullptr && !(s.multi() && s.campaign());
  const bool too_soon = timed && cmd.server_time - s.keep.jump_time < s.n.jump_wait_ms;
  if (too_soon || (flags & kRtcwFlagRespawned) || cmd.up_move < 10) return Press::nothing;
  const int32_t lands = worn != nullptr && worn->lands_ms > 0 ? kRtcwFlagTimeLand : 0;
  return flags & (kRtcwFlagJumpHeld | lands) ? Press::dropped : Press::leaps;
}

// Off the ground at the jump's speed, on top of a rise it had where the worn movement adds them.
void leap(Step& s) {
  RtcwPlayerState& ps = s.ps;
  float& up = ps.velocity[2];
  const bool adds = s.worn() != nullptr && s.worn()->jump_adds && up > 0;
  up = adds ? up + kJumpVelocity : kJumpVelocity;
  ps.ground_entity = kRtcwEntityNone;
  ps.move_flags |= kRtcwFlagJumpHeld;
  s.ground_plane = s.walking = false;
  s.event(kEvJump);
  jump_animation(s, true);
}

bool jump(Step& s) {
  const Press press = jump_press(s);
  if (press == Press::dropped) s.m.cmd.up_move = 0;
  if (press == Press::leaps) leap(s);
  return press == Press::leaps;
}

// What a jump costs: single player's campaign takes a stamina power first, then the stamina,
// and starts the wait; away from the campaign each release takes a flat sum.
void pay_for_jump(Step& s, bool swam) {
  if (s.worn() != nullptr) return;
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
  ps.velocity[2] = s.worn() != nullptr ? s.worn()->water_leap : 350.0f;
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
  const RtcwWornMove* worn = s.worn();
  f.friction = worn != nullptr ? worn->friction : kFriction;
  f.stop_speed = worn != nullptr ? worn->stop_speed : kStopSpeed;
  f.water_level = s.m.water_level;
  f.water_friction = swim_of(s).friction;
  if (ps.powerups[kPowerFlight]) f.extra[f.extra_count++] = kFlightFriction;
  if (ps.move_type == kRtcwMoveSpectator) f.extra[f.extra_count++] = kSpectatorFriction;
  if (s.ladder && f.extra_count < 2) f.extra[f.extra_count++] = kLadderFriction;
  f.seconds = s.seconds;
  set_velocity(s, g3::apply_friction(velocity_of(s), f));
}

// What the speeds scale a wish by: sprinting or running, noclip's triple, and away from the
// campaign the heavy weapons carried at half (multiplayer's flamethrower at seven tenths). Another
// game's movement knows none of it.
float carried_speed(const Step& s, float scale) {
  if (s.worn() != nullptr) return scale;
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
  const float worth = g3::command_scale_wide(s.ps.speed, f, r, u);
  return worth == 0 ? 0 : carried_speed(s, worth);
}

// The keys' wish along the ground, held to what the crouch and the water's depth let a walker.
static g3::MoveWish walkers_wish(Step& s) {
  RtcwCommand cmd = s.m.cmd;
  g3::MoveWish wish = g3::move_wish(g3::ground_wish(s.forward, s.right, s.ground.normal, kOverclip,
                                                    static_cast<float>(cmd.forward_move),
                                                    static_cast<float>(cmd.right_move)));
  wish.speed *= command_scale(s, cmd);
  hold_crouched(s, wish);
  const int32_t depth = s.m.water_level;  // wading slows the walk toward the swim
  if (depth != 0)
    g3::cap_wish(wish,
                 static_cast<float>(s.ps.speed) * g3::wade_scale_wide(depth, swim_of(s).share));
  return wish;
}

void walk_move(Step& s) {
  RtcwPlayerState& ps = s.ps;
  const bool swims_up = s.m.water_level > 2 && sh::dot(s.forward, s.ground.normal) > 0;
  if (swims_up) return water_move(s);  // facing up out of deep water
  if (jump(s)) {
    const bool swam = s.m.water_level > 1;
    swam ? water_move(s) : air_move(s);
    return pay_for_jump(s, swam);
  }
  friction(s);
  const g3::MoveWish wish = walkers_wish(s);
  const bool slick = slick_underfoot(s);
  const float grips = s.worn() != nullptr ? s.worn()->ground_pull : kAccelerate;
  pull(s, wish, slick ? kAirAccelerate : grips);
  if (slick) ps.velocity[2] -= static_cast<float>(ps.gravity) * s.seconds;

  if (s.ground.surface_flags & kSurfSnow)
    ps.entity_flags |= kEfBreath;
  else
    ps.entity_flags &= ~kEfBreath;
  if (!s.multi() && (ps.entity_flags & kEfCigarette)) ps.entity_flags |= kEfBreath;

  // Multiplayer keeps the clipped rest of a body left with no speed across the ground; single
  // player keeps the speed only along a slope that does not turn the body back.
  const g3::SlopeTurn turn = g3::slope_keep(
      velocity_of(s), s.ground.normal, kOverclip,
      s.multi() || s.worn() != nullptr ? g3::SlopeKeep::across : g3::SlopeKeep::ahead);
  set_velocity(s, turn.velocity);
  if (turn.stopped) return;
  carry(s, sh::CollideMedium::ground, false);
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
  if (crouched_everywhere(s)) hold_crouched(s, wish);
  pull_in_air(s, wish);
  if (s.ground_plane)
    set_velocity(s, sh::q3_clip_velocity(velocity_of(s), s.ground.normal, kOverclip));
  carry(s, sh::CollideMedium::air, true);
  face_legs(s);
}

void water_jump_move(Step& s) {
  RtcwPlayerState& ps = s.ps;
  carry(s, sh::CollideMedium::launch, true);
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
  const Swim swim = swim_of(s);
  g3::cap_wish(wish, static_cast<float>(ps.speed) * swim.share);
  if (crouched_everywhere(s)) hold_crouched(s, wish);
  pull(s, wish, swim.pull);
  if (s.ground_plane && sh::dot(velocity_of(s), s.ground.normal) < 0)  // up a slope, same speed
    set_velocity(s, g3::along_plane(velocity_of(s), s.ground.normal, kOverclip));
  carry(s, sh::CollideMedium::water, false);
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
  carry(s, sh::CollideMedium::fly, false);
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
  carry(s, sh::CollideMedium::rungs, false);
  ps.movement_dir = 0;
}

void dead_move(Step& s) {
  if (!s.walking) return;
  set_velocity(s, g3::corpse_slow(velocity_of(s)));
}

}  // namespace ge::classic::detail::rtcw_move
