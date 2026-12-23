// THE WALLS OF A SHEET OF WATER (docs/water.md § The living sheet): the outline of the water at one
// level, off the bodies that share it, as straight pieces in the plan. A volume's hulls are cut at
// the level and joined (the side two hulls share is water, not wall), so a pool a bridge or a
// map's own tree cut into pieces is one water again; a lake gives its shore. The sheet reads them
// as a map of the way to the nearest wall (render/water_plan.wgsl) and turns its waves back there
// (render/water_sheet.wgsl).
//
// ge:summary The outline of the water at a level: hulls cut and joined, a lake's shore, as walls
// ge:keywords water sheet walls plan outline hulls union cut shore pieces winding plan_walls
// ge:skill render water
// ge:test tests/render_water_plan_test.cpp
#pragma once

#include <span>
#include <vector>

#include "water/world.hpp"

namespace ge::render {

// A straight piece of the outline in the plan, m; the water on the same side of every piece.
struct PlanWall {
  float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
};

struct WaterPlan {
  std::vector<PlanWall> walls;
  // Whether the walls stand up out of the water (a volume's) and turn its waves back whole, or lie
  // back as a shore does and let them run out.
  bool sheer = false;
  double box[4] = {0, 0, 0, 0};  // x0, z0, x1, z1 over the walls, m
};

// The outline of `bodies`' water a finger under `level` (world m). A body with neither hulls nor a
// shore (an ocean) has no walls.
WaterPlan plan_walls(std::span<const water::Body* const> bodies, double level);

}  // namespace ge::render
