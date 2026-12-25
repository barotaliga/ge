// engine/render/lava_heat.hpp: a floor over a lava holds its heat down, and only its rim by an open
// edge gets a little; on a device a floor over the pool stills the haze above it.
//
// ge:summary Test: a lava's heat haze stops at a floor, spills a little past its open edge
// ge:keywords test render lava heat-haze shimmer cover ceiling floor spill heat_cover gpu
// ge:skill render water testing
#include "render/lava_heat.hpp"

#include <vector>

#include "check.hpp"
#include "gpu_support.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "render/liquid.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;
namespace ls = ge::lab::liquid_scene;

constexpr uint8_t kFloor = 6;  // 0.3 m over the melt

}  // namespace

TEST(heat_stops_at_a_floor_and_leans_in_a_little_at_its_edge) {
  // 20 by 5 cells of 0.1 m, the first five columns open.
  constexpr int nx = 20, nz = 5;
  std::vector<uint8_t> tops(size_t{nx} * nz, kFloor);
  for (size_t k = 0; k < nz; ++k)
    for (size_t i = 0; i < 5; ++i) tops[k * nx + i] = r::kAirOpen;
  const std::vector<uint8_t> c = r::heat_cover(nx, nz, 0.1, 0.1, tops);
  CHECK(c.size() == size_t{2} * nx * nz);
  if (c.size() != size_t{2} * nx * nz) return;
  for (size_t k = 0; k < nz; ++k) {
    const auto ceiling = [&](size_t i) { return int{c[2 * (k * nx + i)]}; };
    const auto share = [&](size_t i) { return int{c[2 * (k * nx + i) + 1]}; };
    CHECK(ceiling(0) == 0 && share(0) == 255 && share(4) == 255);
    CHECK(ceiling(5) == kFloor && share(5) > 100 && share(5) < 255);
    for (size_t i = 6; i < nx; ++i) CHECK(share(i) <= share(i - 1));
    // Past the spill, none.
    for (size_t i = 11; i < nx; ++i) CHECK(share(i) == 0 && ceiling(i) == kFloor);
  }
}

TEST(a_ceiling_over_the_layer_is_no_cover) {
  CHECK(r::heat_cover(2, 2, 1, 1, std::vector<uint8_t>(4, r::kAirOpen)).empty());
  CHECK(r::heat_cover(2, 2, 1, 1, std::vector<uint8_t>(4, 60)).empty());
  CHECK(!r::heat_cover(2, 2, 1, 1, std::vector<uint8_t>{255, 255, 255, 59}).empty());
  CHECK(r::heat_cover(2, 2, 1, 1, std::vector<uint8_t>(3, 0)).empty());
}

TEST(no_haze_over_a_floored_pool) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  const uint8_t rock[3] = {58, 54, 52};
  ls::Scene s;
  CHECK(ls::make_scene(d, s, rock, 96, 54));
  r::LiquidLook look = *r::find_liquid_look("lava");
  look.lava.shimmer = 0.05;  // strong enough to show at this size
  s.liquids.fumes = false;
  const gw::World world = ls::pit_world("lava", 0);
  const int body = r::add_liquid_body(d, s.liquids, world.bodies[0], look);
  const auto drawn = [&](bool haze) {
    s.liquids.shimmer = haze;
    r::FrameView v =
        ls::view_at(ls::kPitX, ls::kLevel + 1.5, ls::kPitZ - 19, 0, -0.02, -0.4, 2.4, 4);
    v.adapt_cd = r::adapt_for(look, 1.5);
    return ls::draw(d, s, v);
  };
  drawn(false);
  const ge::lab::Picture still = drawn(false);
  CHECK_MSG(ls::changed(still, drawn(true)) > 0.02, "no haze: see fs_air in render/liquid.wgsl");
  const std::vector<uint8_t> floor(16, 0);
  r::set_air_tops(s.liquids.air, body, 4, 4, floor);
  CHECK_MSG(ls::changed(still, drawn(true)) < 0.001,
            "haze through a floor: see heat_share in render/wgsl/liquid_heat.wgsl");
  r::set_air_tops(s.liquids.air, body, 0, 0, {});
  CHECK(ls::changed(still, drawn(true)) > 0.02);
  CHECK(d.errors.load() == 0);
  CHECK(d.pipelines_after_load == 0);
}
