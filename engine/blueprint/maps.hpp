// The grower's way in and out in bytes: a picture's pixels read as OKLab planes, and what was
// grown packed as the maps a renderer samples, laid out as engine/texgen lays out its own:
// colour sRGB; normal +x right, +y up the picture, +z out; ORM occlusion, roughness, metal;
// height grey, its own range stretched over 0..255 (`low` and `high` say which, source texels).
//
// ge:summary Pixels to planes and a grown texture to RGBA8 colour, normal, ORM and height maps
// ge:keywords maps rgba8 pack albedo normal orm height png digest texture upscale blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "blueprint/draw.hpp"

namespace ge::blueprint {

struct MapSet {
  int w = 0, h = 0;
  std::vector<uint8_t> colour, normal, orm, height;  // w * h * 4 each, row-major, y down
  std::vector<uint8_t> glow;                         // only where it was asked for (picture.hpp)
  float low = 0, high = 0;                           // the heights 0 and 255 stand for
};

// `rgba` is w * h * 4 bytes, sRGB; alpha is not read.
LabPlanes planes_of(const std::vector<uint8_t>& rgba, int w, int h);
MapSet pack(const Grown& grown);
// FNV-1a 64 over one map's bytes.
uint64_t map_digest(const std::vector<uint8_t>& map);

}  // namespace ge::blueprint
