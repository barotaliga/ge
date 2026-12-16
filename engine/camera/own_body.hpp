// THE OWN BODY seen in first person: a game that draws the player's own figure under a
// first-person eye moves the eye the way a real head carries it, so a look down at the feet sees
// the chest and legs from where the eyes would be, not from a point floating over the middle of
// the body.
//
// THE HEAD ON THE NECK, in the body's own forward/up plane, every length from the eyes as they
// sit looking level (the game's eye height, moved `eyes_ahead_m` forward of the body's upright
// middle line, which is where a game puts its eye):
//
//   N  the neck's base, `neck_below_m` under the eyes and `neck_behind_m` behind them: the neck
//      bends here, taking `neck_share` of a look up or down;
//   J  the skull's nod joint, `nod_below_m` under and `nod_behind_m` behind the eyes: the head
//      nods here through the rest of the look;
//   E  the eyes.
//
// With the look's pitch c held to [-down_most, up_most] (past either, the eyes turn in the head
// and the head holds still): E(c) = N + R(c * neck_share)(J - N) + R(c)(E0 - J), R(a) a turn by
// `a` in that plane, up positive. Looking down the eyes come forward and down (75 degrees down:
// about 6 cm further forward and 14 cm lower with the defaults); looking up they go back a little.
//
// THE BODY DRAWN: only below `hide_below_m` under the standing eye, so the head and the neck the
// eyes sit in are never drawn into the view (render/morph.hpp's MorphDraw::cut does the cut).
//
// Lengths in metres, angles in radians, the world's conventions (camera/pose.hpp): y up, yaw 0
// along +z turning clockwise from above, pitch positive up.
//
// ge:summary The own body in first person: the eye on a neck and nod joint, moved by the look
// ge:keywords camera own-body body first-person neck head nod eye-pivot look-down v_body
// ge:keywords own_body_eye place_own_body_eye hide-head body-awareness full-body-view
// ge:skill camera
// ge:test tests/camera_own_body_test.cpp
#pragma once

#include "camera/pose.hpp"

namespace ge::camera {

struct OwnBody {
  double eyes_ahead_m = 0.10;             // the eyes ahead of the body's upright middle line
  double neck_below_m = 0.21;             // the neck's base under the eyes
  double neck_behind_m = 0.10;            // and behind them
  double nod_below_m = 0.03;              // the skull's nod joint under the eyes
  double nod_behind_m = 0.085;            // and behind them
  double neck_share = 0.45;               // of a look up or down, the share the neck bends
  double down_most = 1.3089969389957472;  // 75 deg: past it only the eyes turn
  double up_most = 1.0471975511965976;    // 60 deg
  double hide_below_m = 0.12;  // the body is drawn only this far and more under the standing eye
};

// The eyes' offset from where the game puts its eye (on the body's middle line, at its eye
// height) when the look is (`yaw`, `pitch`), world axes, m. Pitch 0: `eyes_ahead_m` forward.
Vec3 own_body_eye(const OwnBody& body, double yaw, double pitch);

// The same offset in the body's plane: `ahead` along the yaw's level forward, `up` along +y.
void own_body_eye_plane(const OwnBody& body, double pitch, double& ahead, double& up);

// Moves `pose.eye` from the middle line to the eyes by its own yaw and pitch.
void place_own_body_eye(const OwnBody& body, Pose& pose);

}  // namespace ge::camera
