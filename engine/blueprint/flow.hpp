// THE FLOW of a picture: which way its lines run at every pixel, and the two steps that redraw a
// grown picture along it. Smoothing ALONG a line takes the source's texel steps out of it;
// shocking ACROSS it pulls the blur back into an edge. Together a rounded, stair-stepped ring
// becomes a ring.
//
// ge:summary The way lines run in a picture, and lines redrawn along it: smoothed along, shocked
// ge:summary across
// ge:keywords flow structure-tensor coherence line-integral shock-filter sharpen antialias
// ge:keywords blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include "blueprint/colour.hpp"

namespace ge::blueprint {

struct Flow {
  Plane x, y;   // along the line, unit
  Plane sure;   // 0..1: how much the neighbourhood runs one way
  Plane slope;  // the gradient's size there, lightness a source texel
};

// `near` is the neighbourhood's sigma in pixels, `scale` the pixels a source texel.
Flow flow_of(const LabPlanes& p, float near, float scale);

// Where the picture has lines, 0..1: a grain is all short edges, each with a way of its own, and
// only what still runs one way over some texels is a line.
Plane lines_of(const LabPlanes& p, int scale);

struct Redraw {
  int passes = 2;
  float near = 1.2f;       // of a texel: the neighbourhood a line's way is read from
  float along = 4;         // texels smoothed along a line, each way, at most
  float straight = 0.94f;  // the cosine a line may bend by from where it set out
  float edge = 0.42f;      // texels: the blur the shock looks for an edge in
  float mark = 0.02f;      // lightness: what stands this far out of its line is a mark across it
  float lean = 0.2f;       // a slope: a line that leans less is upright or level
  float off = 0.007f;      // a colour a texel's mean may move by before the smoothing is undone
  float stairs = 5;        // times that much on a slanted line
  float least = 0.06f;     // lightness a texel: a slope below this is shading and stays soft
};

void redraw_lines(LabPlanes& p, int scale, const Redraw& how = {});

}  // namespace ge::blueprint
