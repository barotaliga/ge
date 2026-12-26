// QUAKE III ARENA'S VIEW IN MOTION: how the first-person view moves on top of the angles and the
// eye the player's state carries, worked out by the client every frame from that state alone.
//
// - THE STRIDE: the state's stride counter (its low seven bits the place in a step, the eighth
//   which foot) gives the step's share, |sin(place x pi)|. The eye rises by share x the speed
//   along the floor x `cg_bobup` (at most 6 units); the view pitches by share x the speed (at least
//   200, so a slow walk still shows it) x `cg_bobpitch` and rolls by the same with `cg_bobroll`,
//   to one side on one foot and the other on the next. Crouched, the pitch and the roll are three
//   times as much.
// - THE RUN: the velocity along the view's forward x `cg_runpitch` tips the pitch (running forward
//   lowers the view); along its right x `cg_runroll` rolls it (a strafe right lowers the right
//   side).
// - A BLOW (`q3_blow`): its kick is the damage, scaled by 40 / the health at 40 health or more,
//   held to 5..10 degrees. From a known way (the state's two bytes: the way
//   toward whoever struck) it pitches and rolls the view the way the blow pushes; with no way (a
//   fall, the world's own harm) it only pitches up. The kick goes out over 100 ms and comes back
//   over 400 ms.
// - DEAD: none of the above; the view lies rolled 40 degrees, looks 15 degrees up and turns to
//   the yaw the state gives (toward the killer).
//
// ge:summary Quake III Arena's view in motion: the stride, the run's tilt, a blow's kick, the dead
// ge:summary view
// ge:keywords q3 view bob stride run-tilt cg_runpitch cg_runroll cg_bobup cg_bobpitch cg_bobroll
// ge:keywords damage-kick blow dead-view q3_view_motion q3_blow view-feel
// ge:keywords q3_wet_lens underwater-lens view-underwater
// ge:skill shooter camera
// ge:test tests/shooters_edge_q3_view_test.cpp
#pragma once

#include "shooters_edge/q3/defs/q3_built.hpp"

#include <cstdint>

#include "shooter/vec.hpp"

namespace ge::classic {

// The player's settings: `cg_runpitch`, `cg_runroll`, `cg_bobup`, `cg_bobpitch`, `cg_bobroll`.
struct Q3ViewFeel {
  float run_pitch = 0.002f, run_roll = 0.005f;
  float bob_up = 0.005f, bob_pitch = 0.002f, bob_roll = 0.002f;
};

// The last blow's kick on the view: its pitch and roll at the full, and when it came (ms; 0 none).
struct Q3ViewKick {
  float pitch = 0, roll = 0;
  int32_t at_ms = 0;
};

// How hard a blow of `damage` taken at `health` kicks the view, 5 to 10: the lower the health,
// the harder. The blood it leaves on the view is as large as the kick.
float q3_blow_kick(int32_t damage, int32_t health);

// Where a blow came from on the view, for the blood it leaves there: across, -1 left .. 1 right,
// and up, -1 below .. 1 above (both 0: a blow with no way, in the middle).
struct Q3BlowPlace {
  float side = 0, up = 0;
};
// The place of a blow the state's two bytes give (the way it went, a byte a 255th of a turn; both
// 255: no way), seen from the view at `view_angles` (degrees).
Q3BlowPlace q3_blow_place(int32_t yaw_byte, int32_t pitch_byte, ge::shooter::Vec3f view_angles);

// The two bytes the state tells a blow going along `way` (map units) by, a 256th of a turn each.
void q3_blow_bytes(ge::shooter::Vec3f way, int32_t& yaw_byte, int32_t& pitch_byte);

// The way a blow the state's two bytes give went (a unit step in the map's axes); zero: no way.
ge::shooter::Vec3f q3_blow_way(int32_t yaw_byte, int32_t pitch_byte);

// A blow of `damage` from the way the state's two bytes give (toward whoever struck; both 255: no
// way), taken at `health`, as the view at `view_angles` (degrees) feels it.
Q3ViewKick q3_blow(int32_t yaw_byte, int32_t pitch_byte, int32_t damage, int32_t health,
                   ge::shooter::Vec3f view_angles, int32_t now_ms);

struct Q3ViewIn {
  ge::shooter::Vec3f velocity;     // units/s
  ge::shooter::Vec3f view_angles;  // pitch down, yaw, roll, degrees
  int32_t bob_cycle = 0;           // the state's stride counter
  bool crouched = false;
  bool dead = false;
  float dead_yaw = 0;  // the dead view's yaw, degrees
  Q3ViewKick blow;
  int32_t now_ms = 0;
};

struct Q3ViewMotion {
  ge::shooter::Vec3f angles;  // added to the view's: pitch, yaw, roll, degrees
  float lift = 0;             // the eye raised, units
};

Q3ViewMotion q3_view_motion(const Q3ViewIn& in, const Q3ViewFeel& feel);

// The lens as it eases from `from` to `to` (degrees across) `since` seconds after the zoom key
// went down or up: a straight line over 0.15 s, `to` from then on (and before a change is seen).
double q3_zoom_lens(double from, double to, double since);

// The eye in water, slime or lava: the lens narrows and widens by up to one degree, slowly (0.4
// breaths a second), off the clock `time_s` (s); degrees taken from its height.
double q3_wet_lens(double time_s);

}  // namespace ge::classic
