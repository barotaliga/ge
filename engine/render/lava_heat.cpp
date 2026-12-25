// The heat haze's cover: each covered cell's distance to the nearest open one, in two sweeps.
//
// ge:summary heat_cover: a distance sweep from a lava's open cells, eased to nothing over a floor
// ge:keywords render lava heat-haze shimmer cover ceiling spill distance sweep heat_cover
// ge:skill render water
// ge:test tests/render_lava_heat_test.cpp
#include "render/lava_heat.hpp"

#include <algorithm>
#include <cmath>

#include "render/lava_air.hpp"
#include "render/liquid.hpp"

namespace ge::render {

std::vector<uint8_t> heat_cover(int nx, int nz, double cell_x, double cell_z,
                                std::span<const uint8_t> tops) {
  if (nx <= 0 || nz <= 0 || tops.size() != static_cast<size_t>(nx) * nz) return {};
  // A ceiling over the haze's own layer covers nothing of it.
  const auto open = [](uint8_t top) { return top * kAirTopStep >= kShimmerHeight; };
  if (std::all_of(tops.begin(), tops.end(), open)) return {};
  const double far = 2 * kHeatSpill + nx * cell_x + nz * cell_z;
  std::vector<double> away(tops.size());  // m, from an open cell's middle
  for (size_t i = 0; i < tops.size(); ++i) away[i] = open(tops[i]) ? 0 : far;
  const double slant = std::hypot(cell_x, cell_z);
  // Down the rows and back up them, each cell taking the shortest way through those behind it.
  const auto sweep = [&](int from, int step) {
    const int count = nx * nz;
    for (int n = 0, at = from; n < count; ++n, at += step) {
      const int i = at % nx, k = at / nx;
      const auto through = [&](int di, int dk, double way) {
        const int a = i + di * step, b = k + dk * step;
        if (a < 0 || a >= nx || b < 0 || b >= nz) return;
        const double by = away[static_cast<size_t>(b) * nx + a] + way;
        double& own = away[static_cast<size_t>(at)];
        own = std::min(own, by);
      };
      through(-1, 0, cell_x);
      through(0, -1, cell_z);
      through(-1, -1, slant);
      through(1, -1, slant);
    }
  };
  sweep(0, 1);
  sweep(nx * nz - 1, -1);
  const double edge = 0.5 * std::min(cell_x, cell_z);  // an open cell's middle to its own edge
  std::vector<uint8_t> out(tops.size() * 2);
  for (size_t i = 0; i < tops.size(); ++i) {
    const bool clear = open(tops[i]);
    const double left = 1 - std::clamp((away[i] - edge) / kHeatSpill, 0.0, 1.0);
    // An open cell's ceiling is none, not a high one: blended with a floor's beside it, it would
    // stand as a slope of heat over the floor.
    out[2 * i] = clear ? 0 : tops[i];
    out[2 * i + 1] = clear ? 255 : static_cast<uint8_t>(std::lround(255 * left * left));
  }
  return out;
}

}  // namespace ge::render
