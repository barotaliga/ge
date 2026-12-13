// engine/render/bakes.hpp: the tables baked on the thread are the ones the passes read (the same
// objects, the decals' atlas byte for byte what engine/detail bakes on the caller's thread), a
// second start makes nothing again, and waiting with nothing started returns.
//
// ge:summary Tests for the renderer's bakes on a thread: same tables, started once
// ge:keywords test render bakes start_bakes wait_bakes cloud-noise mark-atlas
// ge:skill render testing
#include <vector>

#include "check.hpp"
#include "gpu_support.hpp"
#include "render/bakes.hpp"
#include "render/beams.hpp"
#include "render/clouds.hpp"
#include "render/marks.hpp"

namespace {

namespace r = ge::render;

TEST(the_thread_bakes_the_tables_the_passes_read) {
  r::wait_bakes();  // nothing started yet: returns at once
  r::start_bakes();
  r::start_bakes();  // a second start makes nothing again
  r::wait_bakes();
  const std::vector<uint8_t>& noise = r::cloud_noise();
  const std::vector<uint8_t>& billows = r::cloud_detail();
  constexpr size_t kSide = r::kCloudNoiseSize;
  CHECK(noise.size() == kSide * kSide * kSide);
  CHECK(billows.size() == noise.size());
  CHECK(&r::cloud_noise() == &noise);
  CHECK(r::mark_atlas() == ge::detail::bake_atlas(r::kMarkAtlasPx, r::kMarkVariants));
}

TEST(a_noise_texture_made_empty_is_filled_once_the_bake_is_done) {
  const auto device = ge::test::test_device();
  if (!device) return;
  r::CloudNoise later = r::create_cloud_noise(*device, false);
  CHECK(!later.filled && later.view != nullptr);
  r::start_bakes();
  r::wait_bakes();
  CHECK(r::cloud_noise_baked());
  CHECK(r::fill_cloud_noise(later, false) && later.filled);
  CHECK(r::fill_cloud_noise(later, false));  // once: nothing written again
  r::CloudNoise now = r::create_cloud_noise(*device);
  CHECK(now.filled);
  r::CloudNoise waited = r::create_cloud_noise(*device, false);
  CHECK(r::fill_cloud_noise(waited, true) && waited.filled);
}

TEST(a_decal_atlas_made_empty_is_filled_once_the_bake_is_done) {
  const r::BeamSettings now = r::mark_beam_settings(64);
  const r::BeamSettings later = r::mark_beam_settings(64, true);
  CHECK(now.atlas != nullptr && later.atlas == nullptr && later.atlas_later != nullptr);
  CHECK(later.atlas_width == now.atlas_width && later.atlas_height == now.atlas_height);
  r::start_bakes();
  r::wait_bakes();
  CHECK(r::mark_atlas_baked() && later.atlas_ready());
  CHECK(&later.atlas_later() == now.atlas);  // the same table, filled later
}

}  // namespace
