// A brush map's pipelines on a device with a browser's limits (`DeviceOptions::default_limits`: 16
// sampled textures a shader stage): the modern look with the living light's walls, as a web viewer
// draws them, and the classic looks are made with no error of the device's. A layout holds every
// texture it lists, read or not, so a wall that takes more of the frame's part than it reads fails
// here first.
//
// ge:summary Test: a brush map's modern and living pipelines fit a browser's limits
// ge:keywords test brush bsp browser limits default_limits sampled-textures web viewer living-light
// ge:skill brush gpu testing
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_living.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "core/output.hpp"
#include "gpu_support.hpp"
#include "render/sky.hpp"

namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;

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
  return s;
}

// A look's pipelines made for the fixture on a device with a browser's limits.
void made_with(uint32_t looks) {
  // The device's errors name the layout over a limit: seen when this fails.
  ge::core::output::set_output_sink([](const ge::core::output::LogLine& line, void*) {
    if (line.level == ge::core::output::Level::error)
      std::fprintf(stderr, "%s\n", line.message.c_str());
  });
  auto d = ge::test::test_device({.default_limits = true});
  if (!d) return;
  CHECK(d->limits.maxSampledTexturesPerShaderStage == 16);
  const ba::Scene scene = fixture_scene();
  const auto draw = std::make_unique<ba::BspDraw>();
  ge::gpu::PipelineSet pipelines;
  ba::create_bsp(*d, pipelines, *draw, scene, ge::render::frame_layout(*d), looks);
  CHECK(pipelines.finish(*d));
  d->device.Tick();
  d->instance.ProcessEvents();
  CHECK(d->errors.load() == 0);
  CHECK(ba::world_looks_made(*draw, looks));
}

}  // namespace

TEST(a_maps_modern_walls_fit_a_browsers_limits) { made_with(ba::kLooksModern | ba::kLooksLiving); }

TEST(a_maps_classic_walls_fit_a_browsers_limits) { made_with(ba::kLooksGl | ba::kLooksSoft); }
