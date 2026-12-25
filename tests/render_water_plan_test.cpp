// render/water_plan.hpp: the outline of the water at a level: a lone box's four sides, two boxes
// side by side as one pool (the side they share gone, a step between them kept), a hull whose top
// is under the level left out, a pool with an island's hole; a lake's outline as its shore runs.
// And its roofs: a flooded tunnel beside the pool is under one, the pool and a pool cut in slices
// are open to their floor, an arch across a pool shades only what lies under it.
//
// ge:summary Tests for the water's walls: hulls joined at a level, shared sides gone, a shore
// ge:keywords test water sheet walls plan outline union shared-side
// ge:skill render water testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "render/water_plan.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;

gw::Hull box(double x0, double z0, double x1, double z1, double floor, double top) {
  gw::Hull h;
  h.planes = {{.nx = -1, .ny = 0, .nz = 0, .d = -x0},    {.nx = 1, .ny = 0, .nz = 0, .d = x1},
              {.nx = 0, .ny = 0, .nz = -1, .d = -z0},    {.nx = 0, .ny = 0, .nz = 1, .d = z1},
              {.nx = 0, .ny = -1, .nz = 0, .d = -floor}, {.nx = 0, .ny = 1, .nz = 0, .d = top}};
  return h;
}

bool near(double a, double b, double by) { return std::fabs(a - b) <= by; }

double length(const r::WaterPlan& plan) {
  double sum = 0;
  for (const r::PlanWall& w : plan.walls) sum += std::hypot(w.x1 - w.x0, w.z1 - w.z0);
  return sum;
}

// The outline's turns round a place: one inside, none outside.
double turns(const r::WaterPlan& plan, double x, double z) {
  double sum = 0;
  for (const r::PlanWall& w : plan.walls) {
    const double ax = w.x0 - x, az = w.z0 - z, bx = w.x1 - x, bz = w.z1 - z;
    sum += std::atan2(ax * bz - az * bx, ax * bx + az * bz);
  }
  return sum / (2 * 3.14159265358979323846);
}

r::WaterPlan plan_of(const gw::Body& a) {
  const gw::Body* bodies[] = {&a};
  return r::plan_walls(bodies, a.level);
}

constexpr int kSide = 64;
constexpr double kTexel = 0.25;  // the map: 16 m from (0, 0)

struct Depths {
  float open, again;
};
r::WaterRoofs roofs_of(const gw::Body& a) {
  const gw::Body* bodies[] = {&a};
  const double corner[2] = {0, 0};
  return r::plan_roofs(bodies, r::hull_boxes(bodies), a.level, corner, kTexel, kSide);
}
Depths depths_at(const r::WaterRoofs& roofs, double x, double z) {
  const auto i = static_cast<size_t>(x / kTexel), j = static_cast<size_t>(z / kTexel);
  const size_t at = 2 * (j * kSide + i);
  return {roofs.depths[at], roofs.depths[at + 1]};
}

}  // namespace

TEST(a_box_of_water_has_four_walls) {
  gw::Body b;
  b.kind = gw::Kind::volume;
  b.level = 1;
  b.hulls = {box(2, 3, 6, 5, -1, 1)};
  const r::WaterPlan plan = plan_of(b);
  CHECK(plan.sheer);
  CHECK(plan.walls.size() == 4);
  CHECK(near(length(plan), 12, 1e-3));
  CHECK(near(plan.box[0], 2, 1e-4));
  CHECK(near(plan.box[3], 5, 1e-4));
  CHECK(near(turns(plan, 4, 4), 1, 1e-3));
  CHECK(near(turns(plan, 7, 4), 0, 1e-3));
}

TEST(two_boxes_side_by_side_are_one_pool) {
  gw::Body b;
  b.kind = gw::Kind::volume;
  b.level = 0;
  b.hulls = {box(0, 0, 4, 4, -1, 0), box(4, 0, 7, 2, -1, 0)};
  // The L they make: round it is as far as round the 7 by 4 box it lies in.
  CHECK(near(length(plan_of(b)), 22, 0.05));
  CHECK(near(turns(plan_of(b), 4, 1), 1, 1e-3));  // no wall where they meet
  // The same water as two bodies.
  gw::Body one = b, two = b;
  one.hulls.pop_back();
  two.hulls.erase(two.hulls.begin());
  const gw::Body* bodies[] = {&one, &two};
  CHECK(near(length(r::plan_walls(bodies, 0)), 22, 0.05));
}

TEST(only_the_water_at_the_level_counts) {
  gw::Body b;
  b.kind = gw::Kind::volume;
  b.level = 0;
  b.hulls = {box(0, 0, 4, 4, -3, 0), box(4, 0, 8, 4, -3, -1)};  // the second lies under a ledge
  CHECK(near(length(plan_of(b)), 16, 1e-3));
}

TEST(an_island_is_a_hole_in_the_water) {
  gw::Body b;
  b.kind = gw::Kind::volume;
  b.level = 0;
  b.hulls = {box(0, 0, 6, 2, -1, 0), box(0, 4, 6, 6, -1, 0), box(0, 2, 2, 4, -1, 0),
             box(4, 2, 6, 4, -1, 0)};
  const r::WaterPlan plan = plan_of(b);
  CHECK(near(length(plan), 24 + 8, 0.1));
  CHECK(near(turns(plan, 1, 1), 1, 1e-2));
  CHECK(near(turns(plan, 3, 3), 0, 1e-2));
}

TEST(a_lake_is_walled_by_its_shore) {
  gw::Body b;
  b.kind = gw::Kind::lake;
  b.level = 0;
  b.shore = {{.x = 0, .z = 0}, {.x = 0, .z = 5}, {.x = 5, .z = 5}, {.x = 5, .z = 0}};
  const r::WaterPlan plan = plan_of(b);
  CHECK(!plan.sheer);
  CHECK(plan.walls.size() == 4);
  CHECK(near(std::fabs(turns(plan, 2, 2)), 1, 1e-3));
  gw::Body sea;
  sea.kind = gw::Kind::ocean;
  CHECK(plan_of(sea).walls.empty());
}

TEST(a_pool_open_to_its_floor_has_no_roof) {
  gw::Body b;
  b.kind = gw::Kind::volume;
  b.level = 1;
  // Cut in slices as a map's tree cuts it, listed from the bottom up, a hair between two of them.
  b.hulls = {box(2, 2, 8, 8, -3, -1.01), box(2, 2, 5, 8, -1, 1), box(5, 2, 8, 8, -1, 1)};
  CHECK(!roofs_of(b).any);
  gw::Body lake;
  lake.level = 1;
  lake.shore = {{2, 2}, {8, 2}, {8, 8}, {2, 8}};
  CHECK(!roofs_of(lake).any);
}

TEST(a_flooded_tunnel_is_under_a_roof) {
  gw::Body b;
  b.kind = gw::Kind::volume;
  b.level = 1;
  b.hulls = {box(2, 2, 6, 8, -4, 1), box(6, 4, 14, 6, -4, -2)};
  const r::WaterRoofs roofs = roofs_of(b);
  CHECK(roofs.any);
  const Depths pool = depths_at(roofs, 3.1, 5), tunnel = depths_at(roofs, 10.1, 5);
  CHECK(near(pool.open, 5, 1e-4));
  CHECK(pool.again == r::kNoRoof);
  CHECK(tunnel.open == 0);
  CHECK(near(tunnel.again, 3, 1e-4));
  // The ground beside the pool: a texel out it reads the water, further none.
  CHECK(near(depths_at(roofs, 1.9, 5).open, 5, 1e-4));
  CHECK(depths_at(roofs, 1.6, 5).open == 0);
}

TEST(an_arch_shades_the_water_under_it) {
  gw::Body b;
  b.kind = gw::Kind::volume;
  b.level = 1;
  // An arch from 1 m to 2 m under the level across the middle, its water over and under it.
  b.hulls = {box(2, 2, 6, 8, -4, 1), box(6, 2, 8, 8, -4, -1), box(6, 2, 8, 8, 0, 1),
             box(8, 2, 12, 8, -4, 1)};
  const Depths arch = depths_at(roofs_of(b), 7.1, 5);
  CHECK(near(arch.open, 1, 1e-4));
  CHECK(near(arch.again, 2, 1e-4));
}
