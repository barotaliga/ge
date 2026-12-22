// THE FIELDS a region is filled with: a value a texel (colour, height, roughness) rebuilt at any
// scale from the texels of the SAME region, so nothing bleeds across a traced border and an edge
// stays an edge however large it is drawn. Each point fits a plane through the texels round it,
// which carries a gradient on right up to the border.
//
// ge:summary Region-bound moving least squares: a plane a texel grown to any scale, borders crisp
// ge:keywords field region-aware moving-least-squares upsample edge-preserving coverage blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <span>
#include <vector>

#include "blueprint/trace.hpp"

namespace ge::blueprint {

// What each output pixel is made of: up to three regions and their shares.
struct Cover {
  int region[3] = {-1, -1, -1};
  float share[3] = {0, 0, 0};
};
std::vector<Cover> cover_of(const Shapes& shapes, int scale);

// `texels` grown `scale` times. `soft` is how much of a colour step two regions may have and
// still count as one surface (squared distance); `reach` the fit's Gaussian width in texels.
void grow_field(std::span<const Plane* const> texels, std::span<Plane* const> out,
                const Shapes& shapes, const std::vector<Cover>& cover, int scale, float reach,
                float soft);

}  // namespace ge::blueprint
