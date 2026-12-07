// A MAP AS ITS COLLISION ANSWERS, for the `bsp` lab: a map's brushes and curved patches drawn only
// from what the brush trace (brush/trace.hpp) says, by one set of rules. Three panels a row:
//
// - **What a line hits**: from an eye, one line a pixel; where it stops, shaded by the plane hit
//   and the distance. A curved patch shows as its facets.
// - **Where the box stands**: a slice from above 9 units over the eye's start (where a game puts
//   a player down); a cell is open where a player's box placed there is in no solid, paler where
//   nothing is under it.
// - **Where the box lands**: the box swept straight down from each cell (from the first height it
//   is free at: the start's, or up to four steps of 48 above it); the cell coloured by the height
//   it lands at (from the lowest landing to the highest), so floors, stairs, ramps and curved
//   floors read as a height map.
//
// The answers are counted and hashed, and each cell's landing height is handed back, so two sets
// of rules on one map can be held to each other cell by cell. `collision_fixture` is the lab's own
// small world for it: a hall with stairs, a ramp, a pillar, a round column, a hump and a vault.
//
// ge:summary Lab tool: a map drawn from its trace alone: a line's view, the standing slice, falls
// ge:keywords lab bsp brush collision trace view slice stand fall height-map rules patch facet
// ge:keywords fixture hall column vault q2 q3
// ge:skill brush labs
// ge:test tests/brush_trace_q3_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "lab/raster.hpp"
#include "textured_view.hpp"

namespace ge::brush::labs {

// The lab's own world for the collision view, and the eye that looks at it.
BrushWorld collision_fixture();
TexturedEye collision_fixture_eye();

inline constexpr float kNoCell = -1e30f;  // a cell with no height the box is free at
inline constexpr float kNoFloor = 1e30f;  // a cell whose box falls out of the map

struct CollisionCounts {
  int lines = 0, lines_hit = 0;             // the eye's lines, and those that stopped
  int cells = 0, standing = 0, landed = 0;  // the slice's cells; boxes that stand; falls that land
  uint64_t hash = 0xcbf29ce484222325ull;    // every answer's bits, FNV-1a
};

// One row of three panels, each `w` × `h` px, at (x0, y0) of `p`: `map` by `rules` from `eye`
// (its start is 22 units under the eye). `falls`, when given, receives each slice cell's landing
// height in rows of `w` (`kNoCell`, `kNoFloor`).
void draw_collision(lab::Picture& p, int x0, int y0, int w, int h, const Map& map, TraceRules rules,
                    const TexturedEye& eye, CollisionCounts* counts, std::vector<float>* falls);

}  // namespace ge::brush::labs
