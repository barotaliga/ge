// THE BREATH: a first-person head that breathes, faster and deeper after the body has worked. A
// game steps it once a frame with the body's speed and adds its offset to the eye, so a player at
// rest sees the view rise and settle a few millimetres every four seconds, and after a sprint
// sees it heave with every gasp and calm down over the next minute.
//
// THE EFFORT (`BreathState::effort`, 0 rest .. 1 the hardest): the body's speed between a walk
// (`walk_mps`, no effort) and a run (`run_mps`, the hardest), a jump adding `jump_effort`.
// Breathing follows work slowly: the effort climbs toward the speed's by `rise_s` (a sprint of half
// a minute leaves the player well out of breath) and falls back in two parts once the work stops, a
// quick share by `fall_fast_s` and the rest by `fall_slow_s` (the minutes it takes to get the
// breath back).
//
// WHAT THE EFFORT DRIVES (ranges for a healthy adult):
//   the rate    14 breaths a minute at rest, 45 at the hardest
//   the depth   the breath's size, 1 at rest (half a litre) to `depth_most` at the hardest (2.5 L)
//   the shape   inhaling the first 36% of a breath at rest, the exhale passive and done by 80%
//               of the rest, then a pause; at the hardest 47%, and the exhale fills its time
//   the heart   65 beats a minute at rest, 185 at the hardest (a readout for the game's sound)
//
// THE HEAD ON A BREATH: as the lungs fill, the ribs and the collarbones lift the shoulders, which
// carry the neck and head up; the neck extends a little, so the head tips back and comes back a
// little over the spine. At rest that is about a millimetre up and a tenth of a degree back; past
// half effort the neck's own breathing muscles (the scalenes and the sternocleidomastoids) join
// in and the head lifts and tips back far more on each gasp (`gasp_gain`). The volume of the
// breath (`BreathState::volume`, 0 empty .. 1 full) is also what a game swells its figure's chest
// by.
//
// Lengths in metres, angles in radians, the pose's conventions (camera/pose.hpp: y up, pitch up
// positive). Deterministic: the vendored libm, no clock but the steps' `dt`.
//
// ge:summary The breathing head: effort from the body's speed, breath rate and depth, the eye's rise and tip
// ge:keywords camera breath breathing idle exertion effort heart-rate pulse gasp panting tired
// ge:keywords recovery v_breath step_breath place_breath breath_offset respiration lungs chest
// ge:skill camera
// ge:test tests/camera_breath_test.cpp
#pragma once

#include "camera/pose.hpp"

namespace ge::camera {

struct BreathRow {
  double walk_mps = 1.5;         // no effort at or under this speed
  double run_mps = 7.5;          // the hardest effort at or over it
  double jump_effort = 0.04;     // what one jump adds
  double rise_s = 25;            // the effort's climb toward the speed's, time constant
  double fall_fast_s = 20;       // its fall once the work stops: the quick part's time constant
  double fall_slow_s = 120;      // and the slow part's
  double fall_fast_share = 0.6;  // the share of the effort that falls quickly
  double rate_rest = 14, rate_most = 45;          // breaths a minute
  double depth_most = 5;                          // the breath's size at the hardest, rest 1
  double inhale_rest = 0.36, inhale_most = 0.47;  // the share of a breath spent inhaling
  double heart_rest = 65, heart_most = 185;       // beats a minute
  double lift_m = 0.0012;                         // the eye's rise on a resting breath
  double back_m = 0.0008;                         // its move back over the spine
  double tip = 0.0017;                            // its tip back, rad (0.1 deg)
  double gasp_from = 0.4;  // the effort the neck's breathing muscles start at
  double gasp_gain = 2;    // how much more they lift and tip the head at the hardest
};

struct BreathState {
  double effort = 0;  // 0..1
  double slow = 0;    // the slow part of the effort, 0..effort
  double phase = 0;   // 0..1 through the breath, inhaling first
  double volume = 0;  // 0 empty .. 1 full, of this breath
  double depth = 1;   // this breath's size, rest 1
  double heart_bpm = 65;
};

// The eye's move on this breath: `up` m, `back` m (toward the spine), `tip` rad (back, up
// positive), already times `scale`.
struct BreathOffset {
  double up = 0, back = 0, tip = 0;
};

// One frame: the body moving at `speed` m/s on the ground (`grounded`; in the air the effort holds
// its course), `jumped` true on the frame it leaves the ground.
void step_breath(const BreathRow& row, BreathState& st, double speed, bool grounded, bool jumped,
                 double dt);

// The breath's volume at `phase` for an effort (the waveform alone, for tests and labs).
double breath_volume(const BreathRow& row, double effort, double phase);

// The eye's move for the state as it stands, times `scale` (the player's `v_breath` times comfort).
BreathOffset breath_offset(const BreathRow& row, const BreathState& st, double scale);

// Adds the move to a pose: up along +y, back against its yaw's level forward, the tip to its pitch.
void place_breath(const BreathOffset& off, Pose& pose);

}  // namespace ge::camera
