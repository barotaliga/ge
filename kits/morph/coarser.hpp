// A MODEL MADE COARSER, for where it is drawn small: a model with one level of detail gets the
// others the family's own files bring with them.
//
//   levels.push_back(coarser(levels[0], 0.4f));  // four triangles in ten are left
//
// - EDGES FOLD, one end onto the other, the fold that moves the surface least first (the summed
//   squared distances to the planes of the triangles once there), so flat parts go before edges
//   and small parts before the outline. Every vertex left keeps its own place in the skin and its
//   normal, and stands where one of the model's own does, in every frame.
// - THE SKIN HOLDS. Where the skin is cut, a vertex folds along the cut, or takes its place in the
//   skin with it, so no triangle reaches across the picture into another part's; folding so slides
//   the picture a little, and goes after the folds that do not. A rim keeps its course.
// - No triangle turns over, and no part is folded flat onto itself. So a model may stop short of
//   the share asked for.
//
// ge:summary A morph model's triangles thinned to a share of them, for a level of detail
// ge:keywords coarser simplify decimate edge-collapse quadric level-of-detail lod far triangles
// ge:keywords seam morph
// ge:skill morph
// ge:test tests/morph_coarser_test.cpp
#pragma once

#include "morph/model.hpp"

namespace ge::morph {

// `m` with about `share` (0..1) of its triangles, judged by its first frame; `m` itself when it has
// more than one surface or nothing to thin.
Model coarser(const Model& m, float share);

}  // namespace ge::morph
