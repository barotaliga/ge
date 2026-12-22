// THE STRUCTURE: the drawing without its grain. The shapes filled and shaded at the output's size,
// what the grain could not have made by chance (a rivet, a nail, a scratch, a joint: a texel far
// out of it, or a row of texels leaning one way) kept as drawing, and every line redrawn along its
// own way. What it leaves over is the grain, a texel at a time, for the marks to be grown from.
//
// ge:summary The clean drawing at the output's size, and the grain it leaves over
// ge:keywords structure cartoon grain residual coring detail rivet highlight blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include "blueprint/trace.hpp"

namespace ge::blueprint {

struct Structure {
  LabPlanes drawing;  // w*scale x h*scale
  LabPlanes grain;    // the source less the drawing shrunk back, a texel each
  Plane noise;        // the grain's usual size around each texel, OKLab
};

// The source with its colour dither taken out: a small palette mixes hues a texel apart to say one
// between them, so hue is averaged over its near likeness, while lightness is left as it is.
LabPlanes undithered(const LabPlanes& source);

// The source with its lines evened out along themselves, so a joint the dither has broken into
// beads is one line again: what the shapes are read from.
LabPlanes combed(const LabPlanes& source);

Structure build_structure(const LabPlanes& source, const Shapes& shapes, int scale);

}  // namespace ge::blueprint
