// THE TRACE: a small picture read as shapes. Neighbouring texels are merged into regions as long
// as one flat colour explains both about as well as two would (a line or a panel survives, a
// speckle does not), then every border between two regions is followed as a curve: through the
// middle of the steps the texels make, moved by how far a border texel is already blended toward
// the other side, pulled straight inside the half texel it may move, and kept sharp where two
// straight arms meet. The curves have no resolution, so they are drawn at any scale.
//
// ge:summary Regions of a small picture and their borders traced as curves with sharp corners
// ge:keywords trace vectorize vectorise region segmentation merge mumford-shah contour border
// ge:keywords curve corner polyline outline scanline rasterize blueprint label
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "blueprint/colour.hpp"

namespace ge::blueprint {

struct Region {
  Lab colour;
  float area = 0;  // texels
};

struct Point {
  float x = 0, y = 0;
};

// One border: its points in texels (unwrapped, so they may leave the tile), `left` and `right`
// the regions on its two sides walking it (y down).
struct Border {
  int left = 0, right = 0;
  bool closed = false;
  std::vector<Point> points;
  std::vector<uint8_t> corner;  // 1 where the curve turns sharply
};

struct Shapes {
  int w = 0, h = 0;
  std::vector<int> label;  // a region a texel
  std::vector<Region> regions;
  std::vector<Border> borders;
  // One bit a pair of regions: they shade into one another, so what is drawn runs across.
  std::vector<uint64_t> shaded;
  bool shades(int a, int b) const {
    const size_t at = static_cast<size_t>(a) * regions.size() + static_cast<size_t>(b);
    return !shaded.empty() && ((shaded[at >> 6] >> (at & 63)) & 1) != 0;
  }
};

// The regions alone. `weight` is the price of a unit of border, in squared colour distance;
// `least` the texels a region needs to be a shape and not grain.
Shapes merge_regions(const LabPlanes& picture, float weight, float least);
// Every border of `shapes` followed and fitted.
void trace_borders(Shapes& shapes, const LabPlanes& picture);

// Which region covers each sample of a grid `scale` x `sub` times finer than the texels: rows of
// w * scale * sub labels.
std::vector<int> fill_regions(const Shapes& shapes, int scale, int sub);

// Marks the pairs of neighbours that shade into one another: the step at their border is no larger
// than the slope beside it.
void find_shading(Shapes& s, const LabPlanes& picture);

}  // namespace ge::blueprint
