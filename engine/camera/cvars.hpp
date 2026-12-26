// THE CAMERA'S CVARS: every camera setting a player turns, registered on a console (engine/console)
// with a game's own defaults and its WORLD UNIT, and applied to a camera stack once a frame.
//
//   fov                         deg   the first-person lens, horizontal at 4:3 (0: the rows')
//   v_eyeheight                  wu    the eyes over the body, first person (0: the rows')
//   v_bob v_bob_cycle v_bob_up    share, s, share   the stride's height a unit of speed, its
//                                        period, its rising share
//   v_rollangle v_rollspeed      deg, wu/s   the strafe roll and the sideways speed reaching it
//   v_kicktime v_kickpitch v_kickroll   s, deg, deg   the view punch of a hit
//   v_idlescale                    deg   the idle sway at its most (0 off)
//   v_landdip                     share of the rows' landing dip
//   cl_camera                      name  the rung (the game's ladder); only when a game asks
//   cam_chase_dist cam_chase_up    wu    the chase boom's arm (0: the rows')
//   fov_speed                    0..1  how much a boom's lens widens with speed
//   cam_blend                    share every transition's length; 0 cuts
//   v_motion                      0..1  comfort: every motion the player did not command
//   v_shake                       0..1  the shakes alone
//   v_body                        0/1   the player's own body drawn under the first-person eye,
//                                       the eye carried on a neck (camera/own_body.hpp)
//   v_body_ahead v_body_neck v_body_hide   wu   the eyes ahead of the body's middle, the neck's
//                                       base under the eyes, the hidden head's depth (0: the
//                                       game's)
//   v_breath v_jolt               share   the breathing head (camera/breath.hpp) and what blasts,
//                                       blows and hard landings do to it (camera/jolt.hpp); only
//                                       when a game asks
//
// The cvars are BOUND to a `CameraCvars` in their own units, so a set (a cfg, the console, the
// command line) writes a field and the camera never looks a name up. `apply_camera_cvars` turns
// them into metres, seconds and radians (a distance times the world unit, `unit_m`) and writes them
// over the ladder's own rows: the settings struct, every first-person row and the boom named
// `chase`. A length or a lens of 0 leaves the row's own, so a game's ladder stands as it was cut
// until a player turns it. `cl_camera` changes the rung by the edit the game names when it moves.
//
// ge:summary The camera's cvars: fov, v_bob, v_kick, cl_chase, v_motion; units and defaults
// ge:keywords camera cvars cvar settings cfg fov v_eyeheight v_bob v_rollangle v_kickpitch
// ge:keywords cl_camera cam_chase_dist fov_speed cam_blend v_motion v_shake comfort world-unit
// ge:keywords add_camera_cvars apply_camera_cvars apply_first_person_cvars camera-cvars
// ge:keywords camera-defaults v_body v_body_ahead v_body_neck v_body_hide own_body_of own-body
// ge:keywords v_breath breathing v_jolt
// ge:skill camera console
// ge:test tests/camera_cvars_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "camera/camera.hpp"
#include "camera/own_body.hpp"
#include "console/cvar.hpp"

namespace ge::camera {

// A game's defaults, in the cvars' own units, and its world unit.
struct CameraDefaults {
  double unit_m = 1.0;  // metres a world unit
  double fov = 0;       // deg; 0: the rows'
  double viewheight = 0;
  double bob = 0.02, bobcycle = 0.6, bobup = 0.5;
  double rollangle = 2, rollspeed = 5;
  double kicktime = 0.5, kickpitch = 0.6, kickroll = 0.6;
  double idlescale = 0;
  double landdip = 1;
  double chasedist = 0, chaseheight = 0;
  double fovspeed = 1, camblend = 1, motion = 1, shake = 1;
  // The following camera's rows (cam_chase_dist, cam_chase_up, fov_speed, cam_blend, v_shake);
  // false: a game whose views are first-person eyes and its own third person registers none, so no
  // setting is offered that nothing reads.
  bool follow_rows = true;
  // The own body's rows (v_body, v_body_ahead, v_body_neck, v_body_hide); false: a game that draws
  // no figure of its own under the first-person eye registers none. `body` is the build of the
  // game's player model, `body_on` whether it shows at first.
  bool body_rows = false;
  bool body_on = false;
  OwnBody body = {};
  // The breathing head's row (v_breath); false: none. `breath` is its default scale.
  bool breath_rows = false;
  double breath = 0;
  // The jolt's row (v_jolt); false: none. `jolt` is its default strength.
  bool jolt_rows = false;
  double jolt = 0;
  // The rung `cl_camera` starts on; empty: no `cl_camera` (the game names its view its own way).
  std::string_view camera = {};
  std::string_view ladder_names = {};  // the rungs, for cl_camera's help
};

// The values the cvars write, in their own units.
struct CameraCvars {
  double unit_m = 1.0;
  double fov = 0, viewheight = 0;
  double viewlift = 0;   // a game's own raise of the eye (FirstPersonRow::eye_lift_m), units
  bool bobhead = false;  // a game's own: the weapon's bob carried by the eye too (bob_eye)
  bool gunkick = false;  // a game's own: a weapon's kick on firing moves the view
  // A game's own idle sway shape (pitch, yaw, roll): each axis's rate, rad/s, and its degrees at
  // a scale of 1; all 0: the rig's (FirstPersonRow::idle_*).
  double idle_cycle[3] = {0, 0, 0}, idle_level[3] = {0, 0, 0};
  double bob = 0, bobcycle = 0, bobup = 0;
  double rollangle = 0, rollspeed = 0;
  double kicktime = 0, kickpitch = 0, kickroll = 0;
  double idlescale = 0, landdip = 1;
  double chasedist = 0, chaseheight = 0;
  double fovspeed = 1, camblend = 1, motion = 1, shake = 1;
  bool body = false;                                    // v_body
  double body_ahead = 0, body_neck = 0, body_hide = 0;  // units; 0: `body_base`'s
  OwnBody body_base = {};                               // the game's build (CameraDefaults::body)
  double breath = 0;  // v_breath: the breathing head's scale (times v_motion)
  double jolt = 0;    // v_jolt: the jolt's strength (times v_motion)
  std::string camera;
  console::Cvar* camera_cvar = nullptr;  // null when the game did not ask for cl_camera
  uint32_t camera_seen = 0;              // the revision of cl_camera last applied
};

// Register every camera cvar on `cvars` (a player's: archived), bound to `out`.
void add_camera_cvars(console::Cvars& cvars, CameraCvars& out, const CameraDefaults& d);

// The settings struct the cvars say (metres, radians, shares).
CameraSettings camera_settings(const CameraCvars& v);

// The own body the cvars say: the game's build with each length a player set (world units times
// the unit) written over it; the neck's base keeps its slope behind the eyes as it lengthens.
// `base` in place of the game's registered build: a game whose figure changes (another player
// model chosen) hands its build each time.
OwnBody own_body_of(const CameraCvars& v);
OwnBody own_body_of(const CameraCvars& v, const OwnBody& base);

// Write the first-person cvars over one row: `base` is the row as the game cut it (its view height
// and landing dip, which the cvars scale), `out` the row the rig frames with. For a game that
// frames one first-person rig of its own rather than a camera stack.
void apply_first_person_cvars(const CameraCvars& v, const FirstPersonRow& base,
                              FirstPersonRow& out);

// Write the cvars over `cam`: its settings, and each rig's row over `ladder`'s own (the rows the
// camera was made from, in its rung order). When `cl_camera` moved since the last apply, the rung
// it names is taken by `edit` over `seconds` (a name not on the ladder is left, and false
// returned).
bool apply_camera_cvars(CameraCvars& v, std::span<const Rig> ladder, Camera& cam,
                        Edit edit = Edit::blend, double seconds = 0.6);

}  // namespace ge::camera
