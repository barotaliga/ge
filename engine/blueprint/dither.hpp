// THE DITHER of a small palette, which mixes hues a texel apart to say one between them, and THE
// GRAIN: what is left of a source once its drawing is taken from it.
//
// ge:summary Takes a small palette's colour dither out of a source; measures the grain left over
// ge:keywords dither palette undither grain noise hue source texel blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include "blueprint/colour.hpp"

namespace ge::blueprint {

// The source with its hue averaged over its near likeness; its lightness is left as it is.
LabPlanes undithered(const LabPlanes& source);
// The usual size of the grain around each texel: the middle value of the 7 x 7 about it.
Plane grain_size(const LabPlanes& grain);

}  // namespace ge::blueprint
