// render/water_plan.hpp: the outline of the water at a level: a lone box's four sides, two boxes
// side by side as one pool (the side they share gone, a step between them kept), a hull whose top
// is under the level left out, a pool with an island's hole; a lake's outline as its shore runs.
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
