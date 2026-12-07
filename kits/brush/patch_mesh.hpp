// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A CURVED PATCH AS THE GRID IT IS DRAWN BY (46): a map stores a patch as control points, three
// to a curve; what is drawn is a grid of points on those curves, finer where the patch bends.
//
// - **Cutting**: the control grid is held as lines (first its columns). Along the list, three
//   lines make a curve on every row. The curve's middle is measured against the straight line
//   between its ends, the worst row counting: under 0.1 of a unit the piece is flat and its
//   middle line is marked to go; within `error` units it is fine enough; else the piece is halved
//   (two control lines and a new end between them, each the mean of its neighbours) and the first
//   half is measured again. No list grows past `kPatchMeshLines`. Then the same over the rows.
// - **Onto the curves**: every odd line is still a control line off the surface; each of its
//   points moves to the middle of the curve it shapes, down the columns first, then along the rows.
// - **Thinning**: the lines marked flat are taken out.
// - **Turning**: a grid taller than it is wide is turned a quarter, so its rows are the long way.
// - **Normals**: each point's is the mean of the facet normals round it, from its eight
//   neighbours in turn (a neighbour that sits on the point is looked past, up to three away); a
//   grid whose first and last lines lie within a unit of each other on every row counts as closed
//   and looks round the seam.
// - **Colours and coordinates** are blended with the points: a float as the mean of two floats, a
//   colour byte as the two bytes' sum halved, rounding down.
// - **Level of detail**: every line keeps `fine`, one over the distance its curve stood from the
//   straight line when it was measured (0: the line always stays). A renderer far from the patch
//   may leave out the lines whose `fine` is above its budget over the distance.
// - **A line added later** (`patch_mesh_insert`): where another patch's edge has a point between
//   two of this grid's (patch_seams.hpp), a line goes in between them, through that point.
//
// Two triangles a cell, the same diagonal in every cell (`patch_mesh_indices`).
//
// ge:summary A curved patch cut into the grid it is drawn by: halved by error, thinned, normals
// ge:keywords patch mesh grid curve bezier subdivide error flat thin turn normals level-of-detail
// ge:keywords fine lines control-points colours blend patch_mesh_indices build_patch_mesh
// ge:keywords patch_mesh_insert insert-line columns-kept
// ge:skill brush
// ge:test tests/brush_patch_mesh_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

// The most lines a patch's grid has either way.
inline constexpr int kPatchMeshLines = 65;

struct PatchMesh {
  int cols = 0, rows = 0;
  std::vector<Vertex> vertices;           // rows of `cols`
  std::vector<uint8_t> rgba;              // four bytes a vertex; empty when none were given
  std::vector<float> col_fine, row_fine;  // a line's level of detail (above)
};

// The grid for a patch of `width` × `height` control points (rows of `width`; both odd, 3 or
// more, at most `kPatchMeshLines`), cut until no curve strays more than `error` units (above 0).
// `rgba`: four bytes a control point, or empty. False when the sizes do not fit.
bool build_patch_mesh(std::span<const Vertex> control, std::span<const uint8_t> rgba, int width,
                      int height, float error, PatchMesh* out);

// A line added to `mesh` before its column `at` (or, with `row`, its row `at`; 1 .. the line
// count less 1): each of its points the mean of its two neighbours along the other way, as
// colours and coordinates blend, but the point `on` along it, which stands at `point`. The line's
// level of detail is `fine`, and every normal of the grid is worked out again. False (the mesh as
// it was) when the grid is full that way or `at` or `on` is not in it.
bool patch_mesh_insert(PatchMesh* mesh, bool row, int at, int on, const float point[3], float fine);

// The triangles of a grid of `cols` × `rows` vertices starting at vertex `base`, appended to
// `*out`: facing the side the grid's normals point to.
void patch_mesh_indices(int cols, int rows, uint32_t base, std::vector<uint32_t>* out);

// The same of the grid's columns `cols_kept` alone (ascending places among `cols`), every row
// kept: what a grid thinned by distance is drawn by.
void patch_mesh_indices(std::span<const uint16_t> cols_kept, int cols, int rows, uint32_t base,
                        std::vector<uint32_t>* out);

}  // namespace ge::brush
