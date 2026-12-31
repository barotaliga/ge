// QUAKE II'S FIRST-PERSON VIEW, AS ITS SERVER WORKS IT OUT: in Quake II the view's motion is
// the rules' (the client only draws it between frames), so the server works out each player's view
// offset and kick angles once a rules frame (0.1 s) and sends them in the player state. Any game on
// Quake II's rules calls this; docs/camera.md § Shooter's Edge's view tells it beside the
// classic.
//
// - THE BOB: the horizontal speed's stride, its clock (`bob_time`) stepping 0.0625, 0.125 or 0.25
//   a frame by the speed on the ground (5..100, to 210, past it) and keeping its last step in the
//   air; under 5 units a second it stops at 0. Ducked, the clock reads 4 times as fast. The
//   stride's share is |sin(clock x pi)|: its height (share x speed x `bob_up`, at most 6 units)
//   lifts the eye; its pitch (share x speed x `bob_pitch`, x6 ducked) and roll (the same with
//   `bob_roll`, its side flipped each stride) tip the view.
// - THE RUN: the velocity along the view's forward x `run_pitch` into the pitch (forward dips the
//   view), along its right x `run_roll` into the roll (a strafe right leans right side down).
// - A BLOW (`q2_view_blow`, summed over the frame): its count (the points it took, armour
//   included; at least 10) and its push. With a push and alive, the kick is the push x 100 / the
//   health, at least half the count, at most 50; 0.3 of it tips the roll toward the source's side
//   and the pitch away from its front (a blow from ahead tips the view up), fading linearly over
//   0.5 s. A new blow replaces the kick. `q2_view_hard_kick` sets the same channel outright (a
//   weapon's own recoil that lasts).
// - A FALL (`q2_view_fall`, the frame's fall severity, water already counted): 15 or more
//   dips the view: a pitch of half the severity (at most 40) nose down and the eye 0.4 of it
//   lower, fading over 0.3 s.
// - A WEAPON'S KICK (`Q2ViewState::weapon_angles`, `weapon_origin`): set by the shot, held one
//   frame and cleared by `step_q2_view`.
// - THE GUN'S SWAY (`Q2View::gun_angles`): the stride's share x speed tips it, 0.005 into the
//   pitch, 0.01 into the yaw and 0.005 into the roll (yaw and roll flipped each stride); and it
//   lags a turn: the view's change since the last frame (wrapped to -180..180, held to 45 degrees)
//   x 0.2 on each axis, the yaw's x 0.1 into the roll too. `gun_x`, `gun_y` and `gun_z` move it
//   right, forward and down (`Q2View::gun_offset`).
// - HIS OWN WALK (`Q2ViewIn::own_walk`, `own_gun_walk`): a client that draws its own walk (the
//   window's stride view, docs/camera.md) asks for the bob and the run's tilt, or the gun's stride
//   sway, to be left out; the kicks, the turn's lag and the clock stay.
// - DEAD: no kick; the view lies at `kQ2DeadRoll` and looks `kQ2DeadPitch` up, toward the
//   killer (the rules give the yaw).
// - THE OFFSET is the view height, less the fall's dip, plus the bob's height and the weapon's kick
//   origin, held to -14..14 across and -22..30 up so the eye never leaves the box.
//
// One difference from the stock rules, on purpose: the bob's step in the air is each player's own
// (the stock keeps one for every player, so an airborne player took the last one processed).
//
// ge:summary Quake II's view by the server: bob, run tilt, blow and fall kicks, the view offset
// ge:keywords q2 view bob run_pitch run_roll bob_up bob_pitch bob_roll kick-angles view-offset
// ge:keywords damage-kick fall-kick weapon-kick dead-view step_q2_view q2_view_blow
// ge:keywords stride footstep step_q2_stride q2_footstep_heard g_footsteps
// ge:skill classic shooter camera
// ge:test tests/classic_q2_view_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include "shooter/vec.hpp"

namespace ge::classic {

using ge::shooter::Vec3f;

inline constexpr float kQ2ViewFrame = 0.1f;  // the rules frame, s
inline constexpr float kQ2DeadRoll = 40;     // the dead view's roll, degrees
inline constexpr float kQ2DeadPitch = -15;   // the dead view's pitch, degrees (up)

// The server settings (`run_pitch`, `run_roll`, `bob_up`, `bob_pitch`, `bob_roll`).
struct Q2ViewSettings {
  float run_pitch = 0.002f, run_roll = 0.005f;
  float bob_up = 0.005f, bob_pitch = 0.002f, bob_roll = 0.002f;
  float gun_x = 0, gun_y = 0, gun_z = 0;  // `gun_x`, `gun_y`, `gun_z`: the weapon moved, units
};

struct Q2ViewState {
  float bob_time = 0, bob_step = 0;
  float kick_pitch = 0, kick_roll = 0, kick_left = 0;  // the blow's kick and its time left, s
  float fall_value = 0, fall_left = 0;                 // the fall's, degrees and s
  int blow_count = 0, blow_push = 0;                   // this frame's blows, summed
  Vec3f blow_way;                                      // the last blow's way to its source
  Vec3f weapon_angles, weapon_origin;                  // this frame's shot's kick
  Vec3f last_view;                                     // the view's angles a frame ago
  bool have_last = false;
};

// What the frame's player is.
struct Q2ViewIn {
  Vec3f velocity;     // units/s
  Vec3f view_angles;  // pitch down, yaw, roll, degrees
  float view_height = 22;
  float health = 100;
  bool on_ground = true, ducked = false, dead = false;
  // The walk his own client draws instead (the window's `v_stride`, asked by `cl_stride`): the
  // bob's lift, pitch and roll and the run's tilt left out of the view (`own_walk`), the stride's
  // sway left off the gun (`own_gun_walk`). The stride's clock runs on (its footsteps).
  bool own_walk = false, own_gun_walk = false;
};

struct Q2View {
  Vec3f offset;      // the eye over the origin, units
  Vec3f kick;        // added to the view's angles, degrees (pitch down, yaw, roll right side down)
  Vec3f gun_offset;  // the held weapon moved off its place, units (along the world's axes)
  Vec3f gun_angles;  // the held weapon's sway, degrees (pitch, yaw, roll)
};

// A blow taken this frame: its points (armour included), its push, its way from the player
// toward its source (any length; zero: none).
void q2_view_blow(Q2ViewState& st, int points, int push, Vec3f to_source);
// The blow's kick channel set outright (a weapon's lasting recoil), degrees, for 0.5 s.
void q2_view_hard_kick(Q2ViewState& st, float pitch, float roll);
// The frame's fall severity (the speed lost squared x 0.0001, water counted).
void q2_view_fall(Q2ViewState& st, float severity);
// The frame's view, once a rules frame at its end; the frame's blows and shot are spent.
Q2View step_q2_view(Q2ViewState& st, const Q2ViewSettings& set, const Q2ViewIn& in);

// THE STRIDE alone (the bob's clock, above), one rules frame on at horizontal speed `speed`: true
// when it turned over into the next stride (the clock's whole part, 4 times as fast ducked,
// changed), the moment a footstep sounds. `step_q2_view` steps the same clock; another game's rules
// that play Quake II's footsteps (classic remix's `cr_sounds q2`) step only this.
// Inline: the rules packages built as mods step it without linking this plugin.
inline bool step_q2_stride(float& bob_time, float& bob_step, float speed, bool on_ground,
                           bool ducked) {
  const float scale = ducked ? 4.0f : 1.0f;
  const int stride = static_cast<int>(bob_time * scale);
  if (speed < 5) {
    bob_time = 0;
    bob_step = 0;
  } else if (on_ground) {
    bob_step = speed > 210 ? 0.25f : speed > 100 ? 0.125f : 0.0625f;
  }
  bob_time += bob_step;
  return static_cast<int>(bob_time * scale) != stride;
}

// The default footsteps, one picked at random a stride.
inline constexpr const char* kQ2Footsteps[4] = {"player/step1.wav", "player/step2.wav",
                                                "player/step3.wav", "player/step4.wav"};

// Whether a stride's footstep sounds under the server's `g_footsteps` (`when`): 1 running faster
// than 225 on the ground, 2 any pace on the ground, 3 and over always, 0 never.
constexpr bool q2_footstep_heard(int when, bool on_ground, float speed) {
  if (when < 1 || (when < 3 && !on_ground)) return false;
  return when != 1 || speed > 225;
}

}  // namespace ge::classic
