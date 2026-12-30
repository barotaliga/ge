// kits/brush/app/bsp_pools_living.hpp: a map's pools lit by its lamps. The fog fixture's pond lies
// in the open yard and its lava in a pit of the store: the pond has a grid over its box, a lamp
// over the pond lights it from its middle out, a lamp turned down takes its light off the water
// with it, and a pool the day lights leaves the sun and the sky to its shader.
//
// ge:summary Test: a map's water lit by its lamps: a grid a pool, lamp levels, the day
// ge:keywords test bsp living-light pool-light living_pools pool_specs water lava lamp-level
// ge:skill testing brush water
#include "brush/app/bsp_pools_living.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace rl = ge::relight;

ba::LiquidPatch pool(ba::Kind kind, double x0, double z0, double x1, double z1) {
  ba::LiquidPatch p;
  p.kind = kind;
  p.level = -0.1;
  p.box[0] = x0, p.box[1] = z0, p.box[2] = x1, p.box[3] = z1;
  p.area = p.largest = (x1 - x0) * (z1 - z0);
  p.centre[0] = (x0 + x1) / 2, p.centre[1] = (z0 + z1) / 2;
  return p;
}

ba::Scene fixture_scene() {
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(br::fog_fixture(), br::Family::v29, &map, &error), error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/fog.bsp", 0, uint32_t(map.size())});
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < palette.size(); i++) palette[i] = uint8_t(i / 3);
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/fog.bsp", palette, &s, &error), error);
  // The compile writes no liquids: the yard's pond and the store's pit are filled here.
  s.liquids = {pool(ba::kWater, 4.8, 14, 11.2, 22), pool(ba::kLava, 5.6, -15.2, 10.4, -11.6)};
  return s;
}

// The map's light with one lamp 1.5 m over the middle of `body`.
br::LivingLight light_over(const br::Map& map, const ge::water::Body& body) {
  br::LivingInput in;
  ge::bake::Light l;
  l.pos[0] = 0.5 * (body.box[0] + body.box[2]);
  l.pos[1] = body.level + 1.5;
  l.pos[2] = 0.5 * (body.box[1] + body.box[3]);
  l.colour[0] = 4, l.colour[1] = 2, l.colour[2] = 1;
  in.light.lights.push_back(l);
  in.style.push_back(0);
  rl::Spec spec;
  spec.spacing = 0.5;
  spec.lamp_samples = 4;
  spec.gather = 16;
  spec.bounces = 1;
  spec.mood = 0;
  spec.workers = 2;
  return br::living_light(map, in, spec);
}

int first_of(const ba::LiquidWorld& w, ba::Kind kind) {
  for (size_t i = 0; i < w.kinds.size(); i++)
    if (w.kinds[i] == kind) return int(i);
  return -1;
}

}  // namespace

TEST(each_pool_has_a_grid_that_follows_its_lamp) {
  const ba::Scene s = fixture_scene();
  const ba::LiquidRows rows;
  const ba::LiquidWorld w = ba::liquid_world(s, rows);
  const int pond = first_of(w, ba::kWater);
  CHECK(pond >= 0);
  const ge::water::Body& body = w.world.bodies[size_t(pond)];
  const br::LivingLight light = light_over(s.map, body);
  const std::vector<rl::PoolSpec> specs = ba::pool_specs(w);
  CHECK(specs.size() == w.world.bodies.size());
  const std::vector<rl::PoolLight> grids = ba::living_pools(s.map, light, specs);
  CHECK(grids.size() == specs.size());
  const rl::PoolLight& grid = grids[size_t(pond)];
  CHECK(!grid.empty());
  for (int k = 0; k < 4; k++) CHECK(grid.box[k] == body.box[k]);
  CHECK(grid.level == body.level);

  const auto red = [&](float level, int x, int z) {
    std::vector<float> out;
    const float levels[1] = {level};
    rl::light_pool(grid, levels, {}, light.world.scene, nullptr, out);
    return double(out[size_t(z * grid.nx + x) * 3]);
  };
  const double middle = red(1, grid.nx / 2, grid.nz / 2);
  CHECK(middle > 0.5);
  CHECK(red(1, 0, 0) < middle);
  CHECK(std::fabs(red(0.25f, grid.nx / 2, grid.nz / 2) - middle / 4) < 0.01 * middle);
  CHECK(red(0, grid.nx / 2, grid.nz / 2) < 1e-3 * middle);
}

TEST(a_pool_the_day_lights_leaves_the_day_to_its_shader) {
  const ba::Scene s = fixture_scene();
  ba::LiquidWorld w = ba::liquid_world(s, ba::LiquidRows{});
  const int pond = first_of(w, ba::kWater);
  CHECK(pond >= 0);
  if (pond < 0) return;
  double& open = w.open[size_t(pond)];
  double& sky = w.sites[size_t(pond)].sky;
  open = sky = 0;  // under a roof: what day there is comes in the grid
  CHECK(ba::pool_specs(w)[size_t(pond)].day);
  sky = 0.4;
  CHECK(!ba::pool_specs(w)[size_t(pond)].day);
  open = 1, sky = 0;
  CHECK(!ba::pool_specs(w)[size_t(pond)].day);
}

// Lava is the lamp of its room and keeps its own look; slime is lit by the room as water is.
TEST(slime_has_a_grid_and_lava_has_none) {
  const ba::Scene s = fixture_scene();
  const ba::LiquidRows rows;
  const ba::LiquidWorld w = ba::liquid_world(s, rows);
  const int lava = first_of(w, ba::kLava);
  CHECK(lava >= 0);
  const br::LivingLight light = light_over(s.map, w.world.bodies[size_t(lava)]);
  CHECK(ba::living_pools(s.map, light, ba::pool_specs(w))[size_t(lava)].empty());
  ba::LiquidWorld slime = w;
  slime.kinds[size_t(lava)] = ba::kSlime;
  const rl::PoolLight grid = ba::living_pools(s.map, light, ba::pool_specs(slime))[size_t(lava)];
  CHECK(!grid.empty());
  // Under the lamp it is brighter than in its corner, nearly grey, and never past the most.
  std::vector<float> lit;
  const float levels[1] = {1};
  rl::light_pool(grid, levels, {}, light.world.scene, nullptr, lit);
  const size_t middle = size_t((grid.nz / 2) * grid.nx + grid.nx / 2) * 3;
  const auto luma = [&] {
    return 0.2126 * lit[middle] + 0.7152 * lit[middle + 1] + 0.0722 * lit[middle + 2];
  };
  const double before = luma(), warm = lit[middle] - lit[middle + 2];
  CHECK(before > 0.2 && warm > 0);
  ba::slime_light(lit);
  const double eased = 1 / (1 + before / ba::kSlimeMost);
  CHECK(std::fabs(luma() - before * eased) < 1e-5 * before && luma() < ba::kSlimeMost);
  CHECK(std::fabs(lit[middle] - lit[middle + 2] - ba::kSlimeTint * warm * eased) < 1e-4 * warm);
}

TEST(the_work_ends_when_it_is_told_to) {
  const ba::Scene s = fixture_scene();
  const ba::LiquidRows rows;
  const ba::LiquidWorld w = ba::liquid_world(s, rows);
  const br::LivingLight light = light_over(s.map, w.world.bodies[0]);
  const std::atomic<bool> stop{true};
  for (const rl::PoolLight& p : ba::living_pools(s.map, light, ba::pool_specs(w), &stop))
    CHECK(p.empty());
}
