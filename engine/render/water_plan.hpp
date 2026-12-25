// THE WALLS OF A SHEET OF WATER (docs/water.md § The living sheet): the outline of the water at one
// level, off the bodies that share it, as straight pieces in the plan. A volume's hulls are cut at
// the level and joined (the side two hulls share is water, not wall), so a pool a bridge or a
// map's own tree cut into pieces is one water again; a lake gives its shore. The sheet reads them
// as a map of the way to the nearest wall (render/water_plan.wgsl) and turns its waves back there
// (render/water_sheet.wgsl).
//
// ITS ROOFS: where the water goes on under solid ground (a flooded tunnel, an arch, a shelf), the
// light that came in through the surface reaches only as far as it runs through water. `plan_roofs`
// gives, over the same map, how deep the water goes straight down from the surface and where it
// begins again under what stands there; the net of light is held to it
// (render/wgsl/water_sheet_read.wgsl's `light_reaches`).
//
// ge:summary The outline of the water at a level as walls, and the roofs over its flooded parts
// ge:keywords water sheet walls plan outline hulls union cut shore pieces winding plan_walls
// ge:keywords plan_roofs roof tunnel flooded passage overhang caustics light-reach
// ge:skill render water
// ge:test tests/render_water_plan_test.cpp
#pragma once

#include <array>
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

inline constexpr float kNoRoof = 1e3f;  // m: a depth nothing reaches

// A square map over the plan of what stands over the water, `texels` a side, each `texel` m from
// the corner (x0, z0), rows along x. A texel holds two depths under the level, m: how far down the
// water goes from the surface with nothing in it (0 where no surface is open there), and where
// water begins again under what stands in it (kNoRoof: nowhere). Each is grown a texel out over the
// ground, so a wall's own face reads the water before it.
struct WaterRoofs {
  bool any = false;  // some water lies under a roof; else the map is empty and all of it is open
  std::vector<float> depths;  // texels x texels x (open, again)
};
// The box (x0, y0, z0, x1, y1, z1) round each of the bodies' hulls, in their order: worked out once
// for a set of bodies, for `plan_roofs` to be called again as its map moves.
using HullBox = std::array<double, 6>;
std::vector<HullBox> hull_boxes(std::span<const water::Body* const> bodies);
WaterRoofs plan_roofs(std::span<const water::Body* const> bodies, std::span<const HullBox> boxes,
                      double level, const double corner[2], double texel, int texels);

}  // namespace ge::render
