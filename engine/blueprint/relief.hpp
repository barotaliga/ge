// THE RELIEF out of the painted light. Whoever paints a small texture draws its depth as light: a
// bright edge where a raised plate faces the lamp above it, a dark one on the far side, a dark
// line in every joint. This reads that back as a height: what is left of the lightness once the
// changes of PAINT are taken out (a border where the hue changes is a colour, not a slope) is
// solved for the surface that would be shaded so under a lamp from above, and thin dark lines are
// joints however they are lit.
//
// ge:summary Height from the light painted into a texture: paint taken out, slope solved, joints
// ge:summary cut
// ge:keywords relief height shape-from-shading painted-light bevel joint cavity depth lamp
// ge:keywords blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include "blueprint/colour.hpp"
#include "blueprint/trace.hpp"

namespace ge::blueprint {

struct Relief {
  Plane height;   // in texels of the source, mean 0: how far proud
  Plane shade;    // the painted light, in OKLab lightness, mean 0
  Point lamp;     // the way the painted light travels over the tile (y down), unit
  float lit = 0;  // 0..1: how much the painting is lit from one side, against dark in its joints
};

// `picture` at `scale` pixels a source texel.
Relief read_relief(const LabPlanes& picture, const Plane& noise, int scale);

// Shading read as slopes gives every part a round back. What is cast, sawn or laid has flat faces
// and short bevels: slopes under `least` (texels a texel) level out over about `reach` texels, and
// steeper ones stand and close up.
Plane squared_off(const Plane& height, float least, float reach, int scale);

}  // namespace ge::blueprint
