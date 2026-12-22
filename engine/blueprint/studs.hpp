// Studs: rivets and bolt heads found by the way they are painted, lifted out of the picture and
// put back as real domes.
//
// A painter draws every rivet alike: a bright cap, a dark crescent under it and a shadow that
// fades away from the lamp. A few texels of that say enough to know the thing itself, its middle
// and its size to a fraction of a texel. The rest of the picture is grown as if the rivet were
// not there, so nothing of it is left behind as a dent or a wedge.
//
// ge:summary Rivets found by their painted shading, lifted from the source, stamped back as domes
// ge:keywords stud rivet bolt dome template matching primitive recognition stamp blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <vector>

#include "blueprint/colour.hpp"
#include "blueprint/trace.hpp"

namespace ge::blueprint {

struct Stud {
  float x, y, r;   // texels
  Lab paint;       // a flat face of it
  float light;     // how strongly it is shaded, lightness
  float likeness;  // -1..1 against the painter's pattern
};

struct Studs {
  std::vector<Stud> all;
  Point lamp{0, 1};  // the way the light falls, y down
};

Studs find_studs(const LabPlanes& source);
// The source with each stud and its shadow painted over by what lies around it.
LabPlanes without_studs(const LabPlanes& source, const Studs& studs);
// The studs drawn into a grown colour picture; `dome` gets their height, texels, and `cover`
// how much of each pixel is stud.
void stamp_studs(LabPlanes& colour, Plane& dome, Plane& cover, const Studs& studs, int scale);

}  // namespace ge::blueprint
