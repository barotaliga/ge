// Your own body in your eyes (own_body.hpp).
//
// ge:summary v_body: each game's figure's build for the eye on its neck, the figure cut at the neck
// ge:keywords v_body own-body own_body_build apply_own_body own_body_figure body-cut
// ge:skill camera shooter
// ge:test tests/shooters_edge_own_body_test.cpp
#include "shooters_edge/client/own_body.hpp"

#include <algorithm>

#include "brush/map.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kU = ge::brush::kUnitM;  // metres a map unit

// A build in map units, from the game's eye; measured on the figure's standing frame.
ge::camera::OwnBody build_units(double ahead, double neck_below, double neck_behind,
                                double nod_below, double nod_behind, double hide) {
  ge::camera::OwnBody b;
  b.eyes_ahead_m = ahead * kU;
  b.neck_below_m = neck_below * kU;
  b.neck_behind_m = neck_behind * kU;
  b.nod_below_m = nod_below * kU;
  b.nod_behind_m = nod_behind * kU;
  b.hide_below_m = hide * kU;
  return b;
}

}  // namespace

ge::camera::OwnBody own_body_build(std::string_view game_id) {
  // Every build keeps the eye in front of the chest at the deepest look down (75 degrees), so it
  // never looks out from inside the figure. Quake II's man has a deep chest, its front some 9
  // units ahead of his middle where the eye sinks to; his neck meets the shoulders 6 under it.
  if (game_id == "q2") return build_units(9, 6, 4, 2, 3, 5);
  // Quake III Arena's figures carry the eye 26 over the origin and their head on a tag of its
  // own, so only the neck's bend matters: the torso's neck ends 8 under the eye.
  if (game_id == "q3") return build_units(6, 8, 3, 2, 4, 6);
  // Quake's player: his chest's front 3 to 6 units ahead of his middle under the eye, the chin 5
  // units under it, the shoulders 7, the skull's nod a little behind and under the eye.
  return build_units(4, 7, 1, 3, 4, 6);
}

bool eye_under_liquid(const ge::shooter::BrushModel* world, ge::shooter::Vec3f eye) {
  if (world == nullptr) return false;
  const int c = ge::shooter::point_contents(world->hulls[0], eye);
  return c <= ge::shooter::kContentsWater && c >= ge::shooter::kContentsLava;
}

void breathe(OwnBreath& b, double scale, double speed, bool grounded, double climb, bool under,
             double dt, ge::camera::Pose& pose) {
  const bool jumped = b.was_grounded && !grounded && climb > 0;
  b.was_grounded = grounded;
  ge::camera::step_breath(b.row, b.state, speed * kU, grounded, jumped, dt);
  b.air =
      under ? std::max(0.0, b.air - dt / kBreathHoldS) : std::min(1.0, b.air + dt / kBreathBackS);
  if (scale > 0 && b.air > 0)
    ge::camera::place_breath(ge::camera::breath_offset(b.row, b.state, scale * b.air), pose);
}

ge::camera::OwnBody own_body_of_game(const ge::camera::CameraCvars& c, std::string_view game_id) {
  return ge::camera::own_body_of(c, own_body_build(game_id));
}

OwnBodyCut place_own_body(const ge::camera::OwnBody& build, ge::camera::Pose& pose) {
  const double standing = pose.eye.y;
  ge::camera::place_own_body_eye(build, pose);
  OwnBodyCut cut;
  cut.on = true;
  // The cut stays at the neck whatever the look: lower, it would open the chest under an eye
  // looking down into it.
  cut.cut_y = standing - build.hide_below_m;
  // The engine's heading turns clockwise from +z; the map's yaw counter-clockwise from +x.
  cut.yaw_deg = static_cast<float>(90 - pose.yaw * 180 / 3.14159265358979323846);
  return cut;
}

}  // namespace shooters_edge::client
