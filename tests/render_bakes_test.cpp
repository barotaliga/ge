// engine/render/bakes.hpp: the tables baked on the thread are the ones the passes read (the same
// objects, the decals' atlas byte for byte what engine/detail bakes on the caller's thread), a
// second start makes nothing again, and waiting with nothing started returns.
//
// ge:summary Tests for the renderer's bakes on a thread: same tables, started once
// ge:keywords test render bakes start_bakes wait_bakes cloud-noise mark-atlas
// ge:skill render testing
#include <vector>

#include "check.hpp"
#include "render/bakes.hpp"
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

}  // namespace
