// THE OTHER SIDE THROUGH A TELEPORTER (r_teleports_view): which of a map's teleporter panels a
// frame looks through, and where that view stands. The renderer then draws the map once more
// from there (bsp_views.hpp's `BspPortal`) and the panel shows that picture, texel for pixel,
// as a portal surface does (material_portal.hpp, whose carry this reuses).
//
// - **A PANEL** is one of the scene's teleporter panels (draw_data.hpp's `Portal`: the faces of
//   one teleporter merged, its middle, the way it faces, level). **A WAY THROUGH** (`TeleWay`) is
//   what the game knows of a teleporter: the box its trigger tests and the eye a player arrives
//   with (where he stands, the way he faces), in map units.
// - **ONE VIEW A FRAME**: of the panels that face the eye, lie ahead of it and within
//   `reach` units and in a cluster the eye's sees, the nearest whose middle is within
//   `kTeleWayNear` units of a way's box; the others show their field.
// - **THE EYE THROUGH IT** is the frame's eye carried from the panel (its middle, its normal
//   toward the eye) to the arrival (its eye, the way it faces, level), turned about the map's up
//   alone so up stays up: a step toward the panel is a step forward at the far side, a step to
//   its left one to the left there. Nothing behind the arrival's eye is drawn.
//
// ge:summary Which teleporter panel a frame looks through, and the eye at its far side
// ge:keywords teleporter teleport-view other-side r_teleports_view portal panel tele_way
// ge:keywords tele_door arrival
// ge:skill brush render
// ge:test tests/brush_material_portal_test.cpp
#pragma once

#include <span>

#include "brush/app/material_portal.hpp"

namespace ge::brush {
struct Map;
}

namespace ge::brush::app {

struct Portal;

// How near a panel's middle a way's box must come to be its way through, map units.
inline constexpr float kTeleWayNear = 64;

// A teleporter as the game knows it, map units.
struct TeleWay {
  float lo[3] = {}, hi[3] = {};  // the box its trigger tests
  float eye[3] = {};             // the eye a player arrives with
  float look[3] = {1, 0, 0};     // the way he faces, level, unit length
};

// The panel a frame looks through and its far side, ready for `through`.
struct TeleDoor {
  ScenePortal portal;  // plane and middle, map units; its normal toward the eye
  PortalPlace place;   // a camera at the arrival
  int panel = -1;      // the scene's `portals`
  int way = -1;        // the ways'
};

// The eye through `door` for a frame drawn from `eye`: turned about the map's up so the panel's
// normal goes onto the arrival's look turned about (what comes toward the panel goes on ahead),
// set at the arrival's eye; what lies behind that eye is left out (`PortalView::keep`).
PortalView tele_through(const TeleDoor& door, const SceneEye& eye);

// The door the frame from `eye` (map units) looks through, or false. `panels` are the scene's
// (engine metres); `fov_cos` the cosine of the widest angle off ahead a panel's middle may lie.
// With `sight`, a panel whose cluster the eye's cannot see is passed over.
bool tele_door(std::span<const Portal> panels, std::span<const TeleWay> ways, const SceneEye& eye,
               float reach, float fov_cos, const Map* sight, TeleDoor* out);

// THE NEAR PLANE ON THE ARRIVAL'S PLANE: the view's matrix (`portal_frame`'s, camera-relative,
// reversed depth) with its depth row turned so whatever lies behind `plane` (engine metres, kept
// where >= 0) falls before the near plane and is clipped for every pass drawn with it, the models
// too, which read no plane of their own. `eye_m` is the view's eye; `inverse` is made again.
// kTeleObliqueSlope: how fast the depth falls with the distance past the plane (a point farther
// past it than 1/kTeleObliqueSlope times its depth falls behind the far side).
inline constexpr double kTeleObliqueSlope = 0.25;
void tele_oblique(const float plane[4], const float eye_m[3], float view_proj[16],
                  float inverse[16]);

}  // namespace ge::brush::app
