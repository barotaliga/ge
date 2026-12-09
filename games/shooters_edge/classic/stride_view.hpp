// THE STRIDE VIEW: a first-person view that walks, as Quake III Arena moves it, worked out from
// the player's velocity and a stride clock alone, so any classic game can draw it.
//
// - THE STRIDE CLOCK (`StrideClock`): 256 steps a stride of two feet, the low 128 a step and the
//   step above them which foot. On the ground it turns 0.4 steps a millisecond (0.5 crouched, 0.3
//   walking); in the air or the water it waits; standing (under 5 units a second along the floor)
//   it goes back to 0. A game whose state carries the counter (Quake III Arena's) passes its own.
// - THE STRIDE: the step's share, |sin(place in the step x pi)|. The eye rises by share x the
//   speed along the floor x `bob_up` (at most 6 units); the view pitches by share x the speed (at
//   least 200, so a slow walk still shows it) x `bob_pitch` and rolls by the same with
//   `bob_roll`, to one side on one foot and the other on the next. Crouched, the pitch and the
//   roll are three times as much.
// - THE RUN: the velocity along the view's forward x `run_pitch` tips the pitch (running forward
//   lowers the view); along its right x `run_roll` rolls it (a strafe right lowers the right
//   side).
// - THE HELD WEAPON (`stride_gun_sway`): the stride turns it by share x the floor speed, 0.005
//   into the pitch and 0.01 into the yaw and 0.005 into the roll (the last two to one side on
//   one foot and the other on the next), and it drifts with the clock, (the floor speed + 40) x
//   sin(the clock in seconds) x 0.01 on each axis.
//
// Angles are the map's: degrees, pitch down positive, yaw counter-clockwise, roll right side down.
//
// ge:summary The stride view any classic game can draw: the stride clock, the bob, the run's tilt,
// ge:summary the held weapon's sway
// ge:keywords stride-view stride-clock view-bob bob-cycle run-tilt gun-sway weapon-bob v_stride
// ge:keywords stride_motion stride_gun_sway walking-view q3-bob
// ge:skill classic camera
// ge:test tests/classic_stride_view_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "shooter/vec.hpp"

namespace ge::classic {

// How much the stride and the run move the view (map units and degrees). The defaults are Quake
// III Arena's.
struct StrideFeel {
  float run_pitch = 0.002f, run_roll = 0.005f;
  float bob_up = 0.005f, bob_pitch = 0.002f, bob_roll = 0.002f;
};

// The stride clock for a game whose state carries none (above).
struct StrideClock {
  double place = 0;  // 0 .. 256: the low 128 the step, the next 128 the other foot
  // `ms` milliseconds at `floor_speed` (units a second), on the ground or not.
  void step(double ms, float floor_speed, bool on_ground, bool crouched, bool walking);
  int32_t cycle() const { return static_cast<int32_t>(place) & 255; }
};

struct StrideIn {
  ge::shooter::Vec3f velocity;     // units/s
  ge::shooter::Vec3f view_angles;  // pitch down, yaw, roll, degrees
  int32_t cycle = 0;               // the stride clock's (or the state's) counter
  bool crouched = false;
};

struct StrideMotion {
  ge::shooter::Vec3f angles;  // added to the view's: pitch, yaw, roll, degrees
  float lift = 0;             // the eye raised, units
};

// The stride and the run's tilt on the view, added in that order onto `start` (a game's own
// kicks first, so their sum is the same to the bit as one sum).
StrideMotion stride_motion(const StrideIn& in, const StrideFeel& feel, StrideMotion start = {});

// What the stride and the drift turn a held weapon by, added to the view's pitch, yaw and roll
// (degrees), at `floor_speed` (units a second), the clock's `cycle` and the frame's `now_ms`.
std::array<float, 3> stride_gun_sway(float floor_speed, int32_t cycle, int32_t now_ms);

}  // namespace ge::classic
