// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE VIEW THROUGH A PORTAL OR A MIRROR of a 46 map at quality 0 (material_scene.hpp): which of
// the map's portal surfaces a frame looks through, and the eye that view is drawn from. Worked
// out on the CPU; material_draw.hpp draws the view first and the frame's own picture over it.
//
// - **A PORTAL SURFACE** (`ScenePortal`) is one of the map's surfaces whose material sorts as a
//   portal: a flat face (its plane the face's own) or a small mesh (its plane through the first
//   triangle the file names). What stands there is a game's (`PortalPlace`): a place within 64
//   units of the surface's plane, and either nothing more (the surface is a MIRROR) or a camera
//   somewhere else in the map, looking one way, rolled, swaying or spinning about that way.
// - **ONE VIEW A FRAME**: the first portal surface that is in the eye's sight of the map, on
//   the frame (`portal_seen`) and has a place near its plane is looked through; the others show
//   their material alone. A surface is on the frame when its corners are not all off one side of
//   the picture, one of its triangles faces the eye, and, for a camera, its nearest corner is
//   within the material's portal range.
// - **THE EYE THROUGH IT** is the frame's eye carried from the surface's frame (its normal, a
//   vector across it, their cross product, at the place dropped onto the plane) to the camera's
//   (the way it looks and its left both turned about, so the view comes out of the surface; a
//   mirror's is the surface's own with the normal turned about, which makes the eye left-handed:
//   `mirrored`, and a draw then culls the other face). Nothing behind the camera's plane is
//   drawn (`keep`: a point is drawn when its dot with `keep`, less `keep[3]`, is not negative).
//
// Not carried: a portal on a brush model that has moved (the stock maps have none), a view
// through a portal seen in another portal's view (the game refuses it too).
//
// ge:summary The eye through a 46 map's portal or mirror surface: which one a frame shows, its view
// ge:keywords portal mirror portal-view mirror-view portal_view portal_seen scene-eye clip-plane
// ge:keywords portal-range camera misc_portal_surface quality-0 classic-picture material q3
// ge:skill brush render
// ge:test tests/brush_material_portal_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "brush/app/material_scene.hpp"

namespace ge::brush::app {

// An eye on the map: where it stands and its three axes, each unit length. A mirror's view has
// its axes left-handed.
struct SceneEye {
  float at[3] = {};
  float ahead[3] = {1, 0, 0};
  float left[3] = {0, 1, 0};
  float up[3] = {0, 0, 1};
};

// How a portal's camera turns about the way it looks.
enum class PortalTurn : uint8_t {
  still,  // held at `roll`
  sway,   // 4 degrees either side of `roll`, a slow swing
  spin,   // `spin` degrees a second, from level
};

// What a game stands at a portal surface.
struct PortalPlace {
  float origin[3] = {};       // within 64 units of the surface's plane
  bool mirror = true;         // no camera: the surface mirrors what is before it
  float camera[3] = {};       // where the camera stands
  float look[3] = {1, 0, 0};  // the way it looks, unit length
  PortalTurn turn = PortalTurn::still;
  float roll = 0;  // degrees
  float spin = 0;  // degrees a second
};

// The view a frame draws first.
struct PortalView {
  uint32_t portal = 0;  // MaterialScene::portals
  SceneEye eye;
  float keep[4] = {};  // what lies before the camera's plane is drawn
  bool mirrored = false;
  // Where the view's sight of the map is taken from (`potentially_visible`): the camera, or
  // for a mirror the place standing at it (the eye carried through a mirror is behind it).
  float sight_from[3] = {};
};

// A unit vector square to `v` (unit length): the map axis `v` leans least along, dropped onto
// the plane `v` is the normal of.
void across(const float v[3], float out[3]);

// `v` turned `degrees` about the unit vector `axis` (counter-clockwise seen from its tip).
void turned_about(const float axis[3], const float v[3], float degrees, float out[3]);

// True when `portal` is on a frame drawn from `eye` through `rows` (map units to clip space,
// depth 0 .. w): above. `mirror` is whether a mirror stands there (no range then).
bool portal_seen(const MaterialScene& scene, const ScenePortal& portal, const float eye[3],
                 const float rows[4][4], bool mirror);

// The place of `places` that stands at `portal`: of those within 64 units of its plane, the
// one nearest its middle (two surfaces in one plane, a mirror in each of two rooms, each take
// their own); nullptr when none is.
const PortalPlace* place_at(const ScenePortal& portal, std::span<const PortalPlace> places);

// The eye through `portal` as `place` has it, for a frame drawn from `eye` at `seconds`.
PortalView through(const ScenePortal& portal, const PortalPlace& place, const SceneEye& eye,
                   float seconds);

// The view the frame from `eye` (clip rows `rows`) draws first, or false: the first portal of
// the scene that is seen and has a place. With `seen` (one byte a map surface, the eye's
// potentially visible set), a portal surface it does not mark is passed over.
bool portal_view(const MaterialScene& scene, std::span<const PortalPlace> places,
                 const SceneEye& eye, const float rows[4][4], float seconds, PortalView* out,
                 std::span<const uint8_t> seen = {});

}  // namespace ge::brush::app
