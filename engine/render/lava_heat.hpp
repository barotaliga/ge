// WHERE THE HOT AIR OVER A LAVA STANDS (docs/liquids.md § The air over it): it rises off the melt
// that lies open and stops at whatever stands over it. The same tops that hold the smoke down
// (`set_air_tops`, render/lava_air.hpp) are made here into the two things the heat haze asks of a
// place on the pool's plan: how high the ceiling over it is, and how much of the heat rising beside
// it reaches in over that ceiling. Over a floor there is none, but for the last `kHeatSpill` m to
// an open edge, where the column rising past the edge leans in a little.
//
// ge:summary The heat haze's cover over a lava: ceilings and what spills in past an open edge
// ge:keywords render lava heat-haze shimmer cover ceiling floor bridge spill edge heat_cover
// ge:skill render water
// ge:test tests/render_lava_heat_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::render {

inline constexpr double kHeatSpill = 0.5;  // m: how far in over a floor the heat beside it reaches

// Two bytes a cell of `tops` (nx by nz cells of `cell_x` by `cell_z` m, kAirTopStep m a unit, x
// fastest): the ceiling over the melt in the same unit, 0 where there is none; and the share of the
// heat that stands there over any ceiling, 255 in the open. Empty when every cell lies open.
std::vector<uint8_t> heat_cover(int nx, int nz, double cell_x, double cell_z,
                                std::span<const uint8_t> tops);

}  // namespace ge::render
