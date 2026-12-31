// YOUR OWN BODY IN YOUR EYES (v_body): look down in first person and you see your own figure, as a
// real body would be seen from its own head. The engine moves the eye (engine/camera/own_body.hpp:
// the eye on a neck and a nodding head, carried forward and down as it looks down); this is each
// game's part:
//
// - THE BUILD (`own_body_build`): where each game's player figure has its eyes, its neck and its
//   chin, read off the figure's standing frame (Quake's `progs/player.mdl`, Quake II's male, Quake
//   III Arena's legs and torso, whose head is a model of its own), in metres from the game's eye.
//   The player's `v_body_ahead`, `v_body_neck` and `v_body_hide` are laid over it
//   (`apply_own_body`).
// - THE FIGURE (`own_body_figure`): the player as the world places him (FxFrame::self, eased
//   between the server's frames with the eye), stood upright and turned to the look, and cut at
//   the neck so the head the eye sits in is never drawn. Its shadow stays whole (the self's).
//
// The camera behind (cam_chase) draws the whole figure instead; dead, or in an intermission, the
// eye is the game's own. A modern setting: classic mode holds it off (menu/quality.cpp).
//
// ge:summary v_body: each game's figure's build for the eye on its neck, and the figure cut at the
// ge:summary neck drawn in first person
// ge:keywords v_body own-body full-body-awareness first-person-body own_body_build apply_own_body
// ge:keywords own_body_figure body-cut neck look-down v_body_ahead v_body_neck v_body_hide
// ge:keywords v_breath breath-held under-water eye_under_liquid
// ge:skill camera shooter
// ge:test tests/shooters_edge_own_body_test.cpp
#pragma once

#include <string_view>

#include "camera/breath.hpp"
#include "camera/cvars.hpp"
#include "camera/own_body.hpp"
#include "camera/pose.hpp"
#include "shooter/brush_hull.hpp"

namespace shooters_edge::client {

// THE BODY SEEN THIS FRAME: `on` when it is drawn from the eyes, the world height (y, m) the drawn
// figure is cut above (`cut_y`: its head and neck hidden), and the map yaw it faces (`yaw_deg`).
struct OwnBodyCut {
  bool on = false;
  double cut_y = 0;
  float yaw_deg = 0;
};

// The build of the player figure of the game `game_id` ("q1", "q2", "q3"; any other: Quake's),
// metres, from that game's eye.
ge::camera::OwnBody own_body_build(std::string_view game_id);

// THE BREATHING HEAD (v_breath, camera/breath.hpp): the breath's state carried from frame to
// frame, harder and faster after running. Under water the breath is held: the eye's breathing
// fades out as the eye goes under and back in after it comes up (`air`, 0 to 1), the effort still
// kept, so a long swim comes up panting.
struct OwnBreath {
  ge::camera::BreathRow row;
  ge::camera::BreathState state;
  bool was_grounded = true;
  double air = 1;  // how much of the breath the eye shows: 0 under water, 1 in the air
};

// The seconds the breath takes to stop as the eye goes under, and to come back after it surfaces.
inline constexpr double kBreathHoldS = 0.2;
inline constexpr double kBreathBackS = 0.6;

// Whether `eye` (map units) is in water, slime or lava in `world`'s point hull; no world: never.
bool eye_under_liquid(const ge::shooter::BrushModel* world, ge::shooter::Vec3f eye);

// One frame of breathing laid on `pose`: the player's speed over the ground (`speed`, map units a
// second), whether he stands on it and his climb (`climb`, units a second: leaving the ground
// rising is a jump), `scale` v_breath times v_motion (0: the eye untouched, the breath still kept
// so it runs on when turned back on), `under` the eye in a liquid (the breath held).
void breathe(OwnBreath& b, double scale, double speed, bool grounded, double climb, bool under,
             double dt, ge::camera::Pose& pose);

// The build for this frame: `game_id`'s with the player's v_body_* over it.
ge::camera::OwnBody own_body_of_game(const ge::camera::CameraCvars& c, std::string_view game_id);

// The eye of `pose` (standing, first person) moved onto the head of `build`, and where the figure
// drawn below it is cut and which way it faces.
OwnBodyCut place_own_body(const ge::camera::OwnBody& build, ge::camera::Pose& pose);

}  // namespace shooters_edge::client
