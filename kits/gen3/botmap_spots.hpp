// WHAT THE WAYS ASK OF AN AREA (botmap_ways.hpp): what it is, the rims of its floors, and which
// areas lie near it. Worked out once for every area, before any pair is looked at, so that most
// pairs are passed over by their boxes alone.
//
// ge:summary An area as a bot map's ways read it (`Spot`: its rims and boxes) and the grid that
// ge:summary finds the areas near one
// ge:keywords bot-map aas-build botmap ways rims floor-edges broad-phase grid bitset near-areas
// ge:keywords rimbox box_gap spots_of grid_of
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "gen3/aas.hpp"

namespace ge::gen3::spots {

// The least upward part of a normal of a floor.
inline constexpr float kFloorUp = 0.7f;

struct Rim {            // an edge of a floor (or of a level face in a liquid)
  sh::Vec3f a, b, out;  // its ends, and level and away from its face
  int32_t edge = 0;
};

// The box round rims: what two sets of them are held apart by before any of their points are.
struct RimBox {
  sh::Vec3f lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
  void take_in(sh::Vec3f p) {
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
};

// How far apart two boxes are along each axis: never more than any of their points are.
inline sh::Vec3f box_gap(const RimBox& a, const RimBox& b) {
  return {std::max({0.0f, a.lo.x - b.hi.x, b.lo.x - a.hi.x}),
          std::max({0.0f, a.lo.y - b.hi.y, b.lo.y - a.hi.y}),
          std::max({0.0f, a.lo.z - b.hi.z, b.lo.z - a.hi.z})};
}

struct Spot {  // what the ways ask of an area
  bool grounded = false, swims = false, stands = false, pad = false, gate = false, harms = false;
  bool ladder = false;  // against a ladder (a version 38 map's)
  sh::Vec3f mins, maxs;
  sh::Vec3f into;  // a ladder area's: the level way to its ladder
  std::vector<Rim> floors, wets;
  RimBox floor_box;  // round every rim in `floors`
};

// Where a signed edge starts (end 0) or ends (end 1).
sh::Vec3f corner(const Aas& aas, int32_t signed_edge, int32_t end);

// The middle of a face's corners.
sh::Vec3f face_mid(const Aas& aas, const AasFace& face);

inline sh::Vec3f level(sh::Vec3f v) { return {v.x, v.y, 0}; }

// Every area of a bot map, by its number (0 is none).
std::vector<Spot> spots_of(const Aas& aas);

// The areas' boxes on a level grid: every cell a bit an area, set for each whose box touches it.
struct Grid {
  static constexpr float kCell = 256;
  float lo_x = 0, lo_y = 0;
  int32_t nx = 1, ny = 1;
  size_t words = 0;  // a cell's
  std::vector<uint64_t> bits;
  int32_t cell(float v, float lo, int32_t n) const {
    return std::clamp(static_cast<int32_t>((v - lo) / kCell), 0, n - 1);
  }
  // Calls `body` with each cell that `p`'s box, `reach` wider every way, touches.
  template <class Body>
  void cells(const Spot& p, float reach, Body body) const {
    const int32_t x0 = cell(p.mins.x - reach, lo_x, nx), x1 = cell(p.maxs.x + reach, lo_x, nx);
    const int32_t y0 = cell(p.mins.y - reach, lo_y, ny), y1 = cell(p.maxs.y + reach, lo_y, ny);
    for (int32_t y = y0; y <= y1; ++y)
      for (int32_t x = x0; x <= x1; ++x)
        body(static_cast<size_t>(y) * static_cast<size_t>(nx) + static_cast<size_t>(x));
  }
  // Every area whose box comes within `reach` of `p`'s box, level, in number order; `met` is kept
  // between calls for its room only.
  void near(const Spot& p, float reach, std::vector<uint64_t>& met,
            std::vector<int32_t>& out) const {
    out.clear();
    met.assign(words, 0);
    cells(p, reach, [&](size_t c) {
      for (size_t w = 0; w < words; ++w) met[w] |= bits[c * words + w];
    });
    for (size_t w = 0; w < words; ++w)
      for (uint64_t left = met[w]; left != 0; left &= left - 1)
        out.push_back(static_cast<int32_t>(w * 64) + std::countr_zero(left));
  }
};

Grid grid_of(const std::vector<Spot>& spots);

// Whether two areas' boxes are more than `reach` apart, level (and `upright` too when asked).
bool apart(const Spot& a, const Spot& b, float reach, bool upright);

}  // namespace ge::gen3::spots
