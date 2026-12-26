// THE JOLT: what a fight does to a first-person head. A blast nearby shakes the view, less the
// further off it is; a blow tips the head away from where it came from; a hard landing drops the
// eyes and nods them. A game tells it what happened, steps it once a frame and adds the result to
// the pose it already made, so it sits on any game's own view (its bob, its roll, its rules'
// view) and leaves it untouched when nothing happened or the strength is 0.
//
// THE BLAST (`JoltBlast`: a place, a reach, a length, a size): it is felt by
// size x (1 - distance / reach)^2, read against the eye EVERY FRAME, so a player who runs from it
// feels it fade. It does two things:
//   the rumble  smooth waves (camera/shake.hpp) that rise over `rise_s` and die over the blast's
//               length, squared; blasts at once add as energies (the root of their squares) and
//               never pass the row's most.
//   the push    the head rocked away from it, once, as a blow of `blast_push` at its closest.
// A place past the reach feels nothing.
//
// THE BLOW: `size` in points of damage, along the way it travelled. The head goes with it: a blow
// from the front throws it back (the view pitches up), one from the right rolls the view left
// side down, and the eye shifts a little the same way. The tip is a damped spring kicked from rest,
// at its furthest a tenth of a second on, back within half a second with one small swing past.
// Small blows are in proportion to their size, big ones and many together press against the
// row's most (tanh) and never pass it.
//
// THE LANDING: nothing up to `land_from_mps` (an ordinary jump), then in proportion to the fall
// speed over it: the eyes sink on a spring and the view nods down with them.
//
// The aim is never touched: like every camera motion this moves the picture alone. The pitch and
// the yaw take the crosshair off the true aim while they last, so their most is kept small and the
// roll carries the tip.
//
// Lengths in metres, angles in radians, the pose's conventions (camera/pose.hpp: pitch up
// positive, roll right side down positive). The springs are solved exactly over a frame and the
// waves are a function of time, so every display rate draws one path. Deterministic: the vendored
// libm, no clock but the steps' `dt`; no allocation.
//
// ge:summary The jolt: a blast's shake by distance, the head tipped by a blow, a hard landing's dip
// ge:keywords camera jolt view-shake screen-shake explosion blast distance falloff reach rumble
// ge:keywords damage-kick hit-feel head-tip blow direction roll hard-landing land-dip fall nod
// ge:keywords v_jolt step_jolt jolt_blast jolt_blow jolt_landing settle_jolt
// ge:skill camera
// ge:test tests/camera_jolt_test.cpp
#pragma once

#include <cstdint>

#include "camera/follow.hpp"
#include "camera/shake.hpp"
#include "core/quat.hpp"

namespace ge::camera {

struct JoltRow {
  // The tip: the most it turns, and its spring.
  double tip_pitch = 0.044;  // rad (2.5 deg)
  double tip_roll = 0.096;   // rad (5.5 deg)
  double shift_m = 0.025;    // the eye's move along the blow at the most
  double blow_most = 60;     // points of damage that come near the most (three quarters of it)
  Poles tip_poles{2.2, 0.6, 0.0};
  // The blast: the rumble at its most, and the push's size as a share of `blow_most`.
  ShakeRow rumble{.yaw = 0.020,
                  .pitch = 0.026,
                  .roll = 0.044,
                  .offset_m = 0.02,
                  .freq_hz = 9.0};  // its decay and exponent are not read: the blast's length is
  double rise_s = 0.03;
  double blast_push = 0.35;
  // The landing.
  double land_from_mps = 7.5;  // softer landings do nothing
  double land_full_mps = 17;   // the fall speed that comes near the most
  double dip_m = 0.18;         // the eyes' most drop
  double nod = 0.052;          // rad (3 deg) the view nods with it
  Poles dip_poles{2.0, 0.75, 0.0};
};

// One explosion as the head feels it.
struct JoltBlast {
  core::Vec3 at{0, 0, 0};  // world metres
  double reach_m = 12;     // nothing is felt from here on
  double length_s = 0.8;   // how long it rumbles
  double size = 1;         // 1 the rumble's most, beside it
};

inline constexpr int kMaxJoltBlasts = 8;

struct JoltState {
  struct Felt {
    JoltBlast blast{};
    double age = -1;  // s; under 0: laid, not yet stepped
  };
  Felt blasts[kMaxJoltBlasts]{};
  int blast_count = 0;
  double t = 0;  // the waves' clock, s
  Waves waves{};
  // Each a share of the row's most before the soft limit.
  Follower tip_back{};   // the head thrown back (view up)
  Follower tip_right{};  // the head thrown to its right (right side down)
  Follower dip{};        // the eyes down
};

JoltState make_jolt(uint32_t seed);
// A respawn, a teleport, another player's eyes: everything still.
void settle_jolt(JoltState& st);

// What happened since the last frame. A blast past the pool's size takes the place of the one
// nearest its end. `dir` is the way the blow travelled, world, any length (a zero one does
// nothing); `look_yaw` the view's yaw. `fall_mps` is the speed downward at touchdown.
void jolt_blast(JoltState& st, const JoltBlast& b);
void jolt_blow(const JoltRow& row, JoltState& st, core::Vec3 dir, double size, double look_yaw);
void jolt_landing(const JoltRow& row, JoltState& st, double fall_mps);

// How much of a blast is felt at `eye`, 0..size (the falloff alone, for tests and labs).
double jolt_felt(const JoltBlast& b, core::Vec3 eye);

// Advance by `dt` with the eye at `eye` looking along `look_yaw`, and return the move, times
// `scale` (the player's `v_jolt` times comfort). `place_shake` (camera/shake.hpp) puts it on a
// pose. Step it at a scale of 0 too, so a strength turned up later starts still.
ShakeOut step_jolt(const JoltRow& row, JoltState& st, core::Vec3 eye, double look_yaw, double dt,
                   double scale);

}  // namespace ge::camera
