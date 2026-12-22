// A MARK CUT OUT OF A MAP'S SURFACES: a square pressed onto a wall (a bullet's hole, a blast's
// burn, the shadow under a figure) lies on whatever the map has there, so it bends round a
// corner, runs over a step's nose and stops at an edge instead of hanging in the air.
//
// - THE SQUARE (`MarkSquare`): a middle on the surface, the way the mark is pressed (`into`,
//   against the surface's normal), the picture's two axes across it and half its side. It is a
//   box: `before` units off the surface toward whoever looks at it and `behind` units into it.
//   `mark_square` makes one on a surface that faces `normal`, turned `degrees` about it.
// - THE CUT (`cut_mark`): every triangle of the world's surfaces in the leaves the box touches is
//   turned into the square's own frame (across, down, depth) and trimmed to the box there, one
//   bound after another; what is left of it is a PIECE, a convex polygon whose points carry the
//   picture's coordinates (0..1 across the square). A flat face takes the mark when it faces it
//   within `flat_facing`, a triangle of a curved patch within `curved_facing`; triangle soups
//   and skies take none, nor does a texture with one of `bare_flags` or `bare_contents`.
// - THE LIMITS: at most `most_surfaces` of the surfaces the box itself meets are asked (those that
//   only share a leaf with it do not count), in the map's own order, and the cut
//   stops at `most_pieces` pieces; a piece that would pass `most_points` is left out.
//
// The world model alone: a door or a lift takes no mark.
//
// ge:summary A square mark trimmed to the world's surfaces it lies on: pieces with picture coords
// ge:keywords mark-cut cut_mark mark_square mark-square mark-piece decal wall-mark impact-mark
// ge:keywords shadow-blob clip polygon surface fragments nomarks
// ge:skill brush
// ge:test tests/brush_mark_cut_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

struct MarkSquare {
  float at[3] = {};
  float into[3] = {};    // unit: the way the mark is pressed
  float across[3] = {};  // unit: the picture's s grows this way
  float down[3] = {};    // unit: and its t this way
  float half = 0;        // half its side, units
  float before = 32, behind = 20;
};

struct MarkRules {
  uint32_t bare_flags = 0;    // a texture with any of these surface flags takes no mark
  int32_t bare_contents = 0;  // nor one with any of these contents
  // How squarely a surface must face the mark (the cosine between its normal and the way back
  // out of the wall): a flat face at least, a curved patch's triangle more than.
  float flat_facing = 0.5f, curved_facing = 0.1f;
  uint32_t most_surfaces = 64, most_pieces = 128, most_points = 384;
};

struct MarkPoint {
  float pos[3] = {};
  float s = 0, t = 0;  // 0..1 across the square
};

// A convex polygon: MarkCut::points[first, first + count), wound as the triangle it was cut from.
struct MarkPiece {
  uint32_t first = 0, count = 0;
};

struct MarkCut {
  std::vector<MarkPoint> points;
  std::vector<MarkPiece> pieces;
  void clear() {
    points.clear();
    pieces.clear();
  }
};

// The square of half side `half` at `at` on a surface that faces `normal` (need not be unit),
// its picture turned `degrees` about the normal. A zero normal gives a square that cuts nothing.
MarkSquare mark_square(const float at[3], const float normal[3], float degrees, float half);

// `square` cut out of `map`'s world into `out` (cleared first); the number of pieces.
uint32_t cut_mark(const Map& map, const MarkSquare& square, const MarkRules& rules, MarkCut* out);

}  // namespace ge::brush
