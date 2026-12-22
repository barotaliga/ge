// THE STROKES: grass as blades rather than as a stain. Every source texel is taken for the blades
// that made it, so it throws a few of its own colour, thin, bent and tapering, the brighter ones
// lying over the darker, dark at the root where little light comes. Seen from afar they average to
// the texels they grew from.
//
// ge:summary Grass drawn as blades, each the colour of the texel it grew from
// ge:keywords strokes blades grass tuft layering root tip blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include "blueprint/marks.hpp"

namespace ge::blueprint {

// Lays blades over what `marks` holds: its colour, height and fine grain are written anew where a
// blade lies. `where` is how thick they stand, 0..1 a texel.
void grow_blades(Marks& marks, const Structure& s, const Plane& where, int scale, uint32_t seed);

}  // namespace ge::blueprint
