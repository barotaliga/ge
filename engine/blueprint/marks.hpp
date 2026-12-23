// THE MARKS. A texel is the average of what was too small to draw, so growing it means drawing that
// again: the grain the structure left over is broken into flakes, one a source texel, each with its
// texel's own colour and a shape the material gives it (a ragged chip of stone, a scuff, a fibre, a
// blade); then the finer grain below a texel, whose strength follows the source's grain where it
// lies. One set of marks draws every map, so a pit is dark, deep and rough in the same place.
//
// ge:summary The source's grain broken into flakes and finer grain shaped by the material, for
// ge:summary every map
// ge:keywords marks flakes mosaic cells grit pits fibres scratches grain synthesis blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include "blueprint/material.hpp"

namespace ge::blueprint {

struct Marks {
  LabPlanes colour;  // added to the drawing
  Plane height;      // texels
  Plane cut;         // 0..1: a scratch
  Plane lamp;        // how strongly the painter's lamp lights the marks here
  Plane fine;        // the fine grain alone, -1..1, for the roughness
};

// `drawing` is the grown picture, `grain` what of the source is not in it, `noise` the grain's
// usual size around each texel.
struct Ground {
  LabPlanes drawing;  // w * scale x h * scale
  LabPlanes grain;    // a texel each
  Plane noise;        // OKLab, a texel each
};
Marks grow_marks(const Ground& s, const Makeup& m, int scale, uint32_t seed);

// 0..1 off a lattice point and a seed.
float hashed(int x, int y, uint32_t seed);
// A tiling value noise, -1..1, over w x h lattice points.
float lattice_noise(float x, float y, int w, int h, uint32_t seed);

}  // namespace ge::blueprint
