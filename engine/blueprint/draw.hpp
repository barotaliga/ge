// A TEXTURE GROWN: the whole way from a small painted picture to every map a modern surface needs.
//
//   source -> shapes (trace) -> drawing and grain (structure) -> relief from the painted light
//          -> what it is made of (material) -> marks -> the maps
//
// Shrunk back, the colour map is the source again (`proof` says how nearly).
//
// ge:summary A small painted texture grown into colour, height, normal, roughness, metal and
// ge:summary occlusion
// ge:keywords grow texture upscale upscaler blueprint maps albedo normal height roughness metal
// ge:keywords occlusion
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "blueprint/material.hpp"

namespace ge::blueprint {

struct GrowOptions {
  int scale = 8;
  Kind kind = Kind::unknown;  // what the caller knows, from a name or a table
  float delight = 0.0f;       // 0..1: how much of the painted light leaves the colour map
  float relief = 1.0f;        // the depth's strength
  // All that is painted is meant, none of it grain: lettering and icons, that no marks should
  // roughen.
  bool drawn = false;
  uint32_t seed = 1;
};

struct Grown {
  int w = 0, h = 0;
  Kind kind = Kind::unknown;
  LabPlanes colour;
  Plane height;                   // texels of the source, mean 0
  std::vector<float> normal;      // 3 a pixel: x right, y down the picture, z out; unit
  Plane rough, metal, occlusion;  // 0..1
  float proof = 0;                // the mean difference from the source when shrunk back, OKLab
};

Grown grow(const LabPlanes& source, const GrowOptions& o);

}  // namespace ge::blueprint
