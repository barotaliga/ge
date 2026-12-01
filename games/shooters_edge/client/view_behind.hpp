// THE CAMERA BEHIND THE PLAYER, EVERY GAME'S (cam_chase and a recording's chase view): the eye
// moved back along its look and stopped short of the map's walls and of the doors and platforms
// where they stand, and the player's own figure faded in as it goes back.
//
// ge:summary The camera behind the player: back along the look, short of walls and movers
// ge:keywords view_behind behind-mover cam_chase third-person chase-camera own-figure
// ge:keywords own_figure_alpha
// ge:skill shooter camera
// ge:test tests/shooters_edge_q2_session_test.cpp
#pragma once

#include <span>

#include "render/view.hpp"
#include "shooter/brush_hull.hpp"

namespace shooters_edge::client {

// Closer than this (units) the camera is in the player's own head: his figure is not drawn.
inline constexpr double kOwnFigureUnits = 20;
// From this far (units) his figure is drawn solid; nearer it fades out to kOwnFigureUnits.
inline constexpr double kOwnSolidUnits = 60;
// The share of the player's own figure drawn with the camera `behind` units back (0..1).
double own_figure_alpha(double behind);

// `view` moved `units` back from its eye, its heading turned `angle_deg` the way a map yaw turns
// (counter-clockwise from above) first; traced against `world`'s point hull (map units), stopping
// short of a wall. The distance it went back, units (0: `units` not above 0, or a wall at once).
// `movers` (the doors and platforms where they stand this frame, each its brush model and its
// offset, map units) stop it too.
struct BehindMover {
  const ge::shooter::BrushModel* model = nullptr;
  double offset[3] = {0, 0, 0};  // map units
};
// `up` units raise the camera above the eye first (`cam_up`), stopped short of a ceiling.
double view_behind(ge::render::FrameView& view, double units, double angle_deg,
                   const ge::shooter::BrushModel* world, std::span<const BehindMover> movers = {},
                   double up = 0);
}  // namespace shooters_edge::client
