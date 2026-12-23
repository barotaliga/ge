// A LIQUID'S FACE CUT ON A GRID, as the classic 3D-card renderers drew their liquids: the face's
// polygon is split along the map's own axes at whole multiples of the grid's size until no piece
// is wider than a cell (a cut nearer than 8 units to the piece's edge is left out), and the
// ripple is worked out at the pieces' corners alone, straight between them. So the picture of a
// rippling liquid in that look hangs on where the corners are, and on how each piece is fanned:
// from its own first corner, or from a point added at the mean of its corners.
//
// The two-layer sky's clouds are placed at the same pieces' corners.
//
// `warp_grid` cuts one polygon (`WarpPoint`s in the face's own order, the map's units and its
// texels) and appends the pieces' points and triangles; a cut's new corner carries the place and
// the texels blended along the edge it lies on.
//
// ge:summary A liquid face cut on the map's grid into fanned pieces, for the GL look's ripple
// ge:keywords warp grid subdivide liquid ripple gl-look fan centre polygon cut pieces vid_ref
// ge:skill brush render
// ge:test tests/brush_warp_grid_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::brush::app {

struct WarpPoint {
  float pos[3] = {};
  float st[2] = {};
};

// Cuts `polygon` (3 corners or more, convex, in order) on a grid of `size` map units and appends
// each piece to `points` and `indices` (three a triangle, into `points`). `centre`: a piece is
// fanned from a point added at the mean of its corners (else from its first corner).
void warp_grid(std::span<const WarpPoint> polygon, float size, bool centre,
               std::vector<WarpPoint>* points, std::vector<uint32_t>* indices);

}  // namespace ge::brush::app
