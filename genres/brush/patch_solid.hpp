// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A CURVED PATCH AS A SOLID (46): the flat facets a box or a line is swept against where a map's
// surface is a biquadratic patch. A patch has no thickness, so each facet is a triangle or a
// quad of the patch's grid with planes round it: its own plane, a border plane along each edge,
// bevels for a box's corners, and its own plane again facing the other way as its back. The trace
// (trace.hpp) clips a move against a facet as against a thin brush.
//
// - **The grid**: the control points, columns first. A column between two others is dropped when
//   the curve through the three stays within 16 units of the straight line (measured at the
//   curve's middle, on every row), else the piece is halved (three new columns for one) until it
//   does; then columns within 0.1 of their neighbour on every axis are dropped; then the same over
//   the rows. What is left are points on the curve. A grid whose first and last columns (or rows)
//   lie within 0.1 of each other wraps: its end facets border the ones at the start.
// - **Planes** are shared by a patch's facets: a triangle whose three corners lie within 0.1 of a
//   plane already there, facing the same way, takes it. Each grid cell is one facet of four
//   borders when its two triangles share a plane, else two of three.
// - **Borders**: the plane of the neighbouring triangle across an edge; where there is none, or
//   it is the facet's own plane, a plane through the edge and 4 units up the facet's normal. A
//   border whose points all lie on it is dropped with its facet. `inward` says which side of the
//   border the facet lies on.
// - **Bevels**: the facet's outline (its plane's winding chopped by the borders) gives its box;
//   the six axial planes of that box and, for every slanted edge, the planes through it along
//   each axis that keep the outline behind them, each added once.
// - **The numbers**: every sum and product is one float operation in the order written in
//   patch_solid.cpp; a comparison against 0.1, 0.0001 or 0.02 is made in double. The same control
//   points give the same planes on every machine (tests/golden/brush_patch_solid.txt).
//
// A patch may take at most `kMaxPatchFacets` facets, `kMaxPatchPlanes` planes and a grid of
// `kMaxPatchGrid` a side; `build_patch_solid` refuses one past them.
//
// ge:summary A curved patch as a solid: its grid flattened to facets with border and bevel planes
// ge:keywords patch curve solid collision facet border bevel winding grid subdivide wrap plane
// ge:keywords patch-collide build_patch_solid signbits inward degenerate
// ge:skill brush
// ge:test tests/brush_patch_solid_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ge::brush {

inline constexpr int kMaxPatchGrid = 129, kMaxPatchFacets = 1024, kMaxPatchPlanes = 2048;
// A facet's borders: 4 edges, 6 axial bevels, 16 edge bevels, its back, and room for one more.
inline constexpr int kMaxFacetBorders = 28;

struct PatchPlane {
  float n[3] = {};
  float d = 0;
  uint8_t signbits = 0;  // bit k set when n[k] < 0: which corner of a box reaches the plane first
};

struct PatchFacet {
  int32_t plane = -1;   // its own plane, into PatchSolid::planes
  int32_t borders = 0;  // the last is its own plane as its back
  int32_t border[kMaxFacetBorders] = {};
  bool inward[kMaxFacetBorders] = {};  // the border's normal points into the facet
};

struct PatchSolid {
  float lo[3] = {}, hi[3] = {};  // the grid's bounds, grown by 1
  std::vector<PatchPlane> planes;
  std::vector<PatchFacet> facets;
};

// The solid of a patch of `width` × `height` control points (both odd, 3 or more, at most
// `kMaxPatchGrid`), `points` three floats a point in rows of `width`. False with the reason in
// `*why` when the patch is past a limit or a point is not a number.
bool build_patch_solid(std::span<const float> points, int width, int height, PatchSolid* out,
                       std::string* why);

}  // namespace ge::brush
