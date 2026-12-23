// A POOL CUT TO WHERE THE MAP HAS IT. Our water, lava and slime are drawn over a pool's box
// (draw_data.hpp's `LiquidPatch`), and a box also takes in what the pool goes round: a corridor
// that runs slantwise through it below its level, a floor in its corner. The map has no surface
// there and it is dry. `cut_to_liquid` finds such places and gives the pool as rectangles that keep
// clear of them:
//
// - THE PLAN: the box in cells of `kCutCellM` (coarser for a lake), each WET (a top of the map's
//   lies there), HIDDEN (solid at the level, or liquid under a cover: whatever is drawn there is
//   behind the map) or DRY (open to the air with no liquid under it).
// - A dry place counts from three cells across; a thinner one is a cell's rounding at an edge.
// - THE RECTANGLES: the one that lays the most wet cells and no dry one, again and again until none
//   is left. They may run on into what is hidden, so a slanted wall takes a stair inside its own
//   thickness, and no two lie over the same wet cell.
//
// A pool with no dry place in its box comes back whole. So does a lava that would need a piece
// narrower than `kCutLavaLeastM`: lava's swell stops at a body's edge (render/lava.wgsl's
// `vs_main`), and on a sliver it stops within millimetres, a dark step across the lava.
//
// ge:summary A pool's box cut into rectangles that keep off the dry floor it goes round
// ge:keywords pool cut liquid water lava slime dry floor corridor diagonal rectangles cut_to_liquid
// ge:keywords leak through wall flood level-with-floor
// ge:skill brush water
// ge:test tests/brush_pool_cut_test.cpp
#pragma once

#include <vector>

#include "brush/app/draw_data.hpp"

namespace ge::brush::app {

inline constexpr double kCutCellM = 0.1;       // m: a cell's side (4 map units)
inline constexpr int kCutCells = 40'000;       // the most cells a pool's plan takes
inline constexpr int kCutPieces = 32;          // the most rectangles a pool is cut into
inline constexpr double kCutLeftOut = 0.02;    // the most of its top left out before it stays whole
inline constexpr double kCutLavaLeastM = 0.5;  // m: the narrowest a lava is cut

// `pool` (one of the world's, not a model's) as the rectangles it is drawn by: each with its own
// box, area and centre, the rest the pool's. Itself alone where its box holds nothing dry, or where
// `most` rectangles would leave out more than `kCutLeftOut` of it.
std::vector<LiquidPatch> cut_to_liquid(const Map& map, const LiquidPatch& pool,
                                       int most = kCutPieces);

}  // namespace ge::brush::app
