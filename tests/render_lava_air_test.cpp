// engine/render/lava_air.hpp: a pool's map covers it with its margin in whole mips however large it
// is; and on a device the smoke stands over an open melt, hides nothing where the tops say no air
// stands, moves by itself, and is gone with the game's switch, with no GPU error and no pipeline
// made after the load.
//
// ge:summary Test: the smoke over a lava: the map's shape, the smoke drawn, moved, covered and off
// ge:keywords test render lava air smoke fumes air-map tops ceiling set_air_tops gpu
// ge:skill render water testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu_support.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "render/lava_air.hpp"
#include "render/liquid.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;
namespace ls = ge::lab::liquid_scene;

constexpr uint32_t kW = 96, kH = 54;

}  // namespace

TEST(a_pools_map_covers_it_with_its_margin_in_whole_mips) {
  for (const double wide : {0.5, 6.0, 40.0, 700.0}) {
    const std::array<double, 4> box{-3, 5, -3 + wide, 5 + 0.3 * wide};
    const r::AirMapShape s = r::air_map_shape(box);
    CHECK(s.nx % (1u << (r::kAirMips - 1)) == 0 && s.nz % (1u << (r::kAirMips - 1)) == 0);
    CHECK(s.nx <= r::kAirMapMost && s.nz <= r::kAirMapMost && s.cell >= r::kAirCell);
    CHECK(s.x <= box[0] && s.z <= box[1]);
    CHECK(s.x + s.nx * s.cell >= box[2] && s.z + s.nz * s.cell >= box[3]);
  }
}

TEST(smoke_stands_over_the_melt_and_not_under_a_floor) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  const uint8_t rock[3] = {58, 54, 52};
  ls::Scene s;
  CHECK(ls::make_scene(d, s, rock, kW, kH));
  r::LiquidLook look = *r::find_liquid_look("lava");
  look.lava.shimmer = 0;
  const gw::World world = ls::pit_world("lava", 0);
  const int body = r::add_liquid_body(d, s.liquids, world.bodies[0], look);
  const auto drawn = [&](double t) {
    r::FrameView v =
        ls::view_at(ls::kPitX, ls::kLevel + 2.5, ls::kPitZ - 19, 0, -0.1, -0.4, 2.4, t);
    v.adapt_cd = r::adapt_for(look, 1.5);
    return ls::draw(d, s, v);
  };
  s.liquids.fumes = false;
  drawn(4);
  const ge::lab::Picture clear = drawn(4);
  s.liquids.fumes = true;
  const ge::lab::Picture smoky = drawn(4);
  CHECK_MSG(ls::changed(clear, smoky) > 0.05, "no smoke: see fs_air in render/lava_air.wgsl");
  ge::lab::Picture later = smoky;
  for (int k = 1; k <= 10; ++k) later = drawn(4 + 0.1 * k);
  s.liquids.fumes = false;
  const ge::lab::Picture later_clear = drawn(5);
  CHECK(ls::changed(later_clear, later) > 0.05);
  // A floor over all of it: the byte 0 in every cell.
  s.liquids.fumes = true;
  const std::vector<uint8_t> none(16, 0);
  r::set_air_tops(s.liquids.air, body, 4, 4, none);
  CHECK_MSG(ls::changed(later_clear, drawn(5)) < 0.001,
            "smoke under a floor: see air_over in render/lava_air_map.wgsl");
  r::set_air_tops(s.liquids.air, body, 0, 0, {});
  CHECK(ls::changed(later_clear, drawn(5)) > 0.05);
  CHECK(d.errors.load() == 0);
  CHECK(d.pipelines_after_load == 0);
}
