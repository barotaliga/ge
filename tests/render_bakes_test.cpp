// engine/render/bakes.hpp: the tables baked on the thread are the ones the passes read (the same
// objects, the decals' atlas byte for byte what engine/detail bakes on the caller's thread), a
// second start makes nothing again, and waiting with nothing started returns.
//
// ge:summary Tests for the renderer's bakes on a thread: same tables, started once
// ge:keywords test render bakes start_bakes wait_bakes cloud-noise mark-atlas
// ge:keywords faces_later create_sky_faces
// ge:skill render testing
#include <vector>

#include "check.hpp"
#include "gpu_support.hpp"
#include "render/bakes.hpp"
#include "render/beams.hpp"
#include "render/blackbody.hpp"
#include "render/clouds.hpp"
#include "render/frame.hpp"
#include "render/marks.hpp"
#include "render/moon_maps.hpp"
#include "render/sky.hpp"
#include "render/stars.hpp"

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
  CHECK(&r::blackbody_rows() == &r::blackbody_rows());  // made once
  float copy[r::kBlackbodyRows][4];
  r::blackbody_table(copy);
  bool same = true;
  for (uint32_t i = 0; i < r::kBlackbodyRows; ++i)
    for (int c = 0; c < 4; ++c) same = same && copy[i][c] == r::blackbody_rows().rows[i][c];
  CHECK(same);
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
  if (later.atlas_ready == nullptr || later.atlas_later == nullptr) return;
  r::start_bakes();
  r::wait_bakes();
  CHECK(r::mark_atlas_baked() && later.atlas_ready());
  CHECK(&later.atlas_later() == now.atlas);  // the same table, filled later
}

// The stars' field is worked once a process: every sky made after uploads the same.
TEST(the_stars_field_is_worked_once_and_every_sky_uploads_it) {
  r::start_bakes();
  r::wait_bakes();
  const std::vector<float>& once = r::star_field();
  CHECK(&once == &r::star_field());
  r::prepare_moon_maps();  // made already by the thread: returns at once
}

TEST(a_sky_made_with_faces_later_has_none_until_asked) {
  const auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  ge::gpu::PipelineSet pipelines;
  const wgpu::Buffer uniforms =
      r::make_buffer(d, "test.uniforms", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  const wgpu::BindGroupLayout layout = r::frame_layout(d);
  r::Sky later;
  later.faces_later = true;
  r::create_sky(d, pipelines, later, uniforms, layout);
  CHECK(later.star_group == nullptr && later.stars == nullptr);
  CHECK(later.moon.texture == nullptr && later.moons.albedo == nullptr);
  CHECK(later.star_layout != nullptr && later.draw_pipelines == &pipelines);
  const size_t before = pipelines.size();  // the sky pass's pipelines not made yet:
  constexpr size_t kDraws = 5;  // the sky, the painted sky and its mirror, the stars, the flights
  r::create_sky_faces(d, later);
  CHECK(later.star_group != nullptr && later.stars != nullptr);
  CHECK(pipelines.size() == before + kDraws && later.p_draw == before);
  CHECK(later.draw_pipelines == nullptr && pipelines.finish(d));
  const wgpu::BindGroup made = later.star_group;
  r::create_sky_faces(d, later);  // once: nothing made again
  CHECK(later.star_group.Get() == made.Get());
  ge::gpu::PipelineSet pipelines_now;
  r::Sky now;
  r::create_sky(d, pipelines_now, now, uniforms, layout);
  CHECK(now.star_group != nullptr && now.moon.texture != nullptr);
  CHECK(now.draw_pipelines == nullptr && pipelines_now.size() == before + kDraws);
}

}  // namespace
