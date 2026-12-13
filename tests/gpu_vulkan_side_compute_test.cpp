// Async compute on the native side path's Vulkan device (M105j): a compute pipeline from SPIR-V,
// two dispatches over two storage buffers in flight at once, each returned from before it ends and
// ended by its ticket, the buffers read back with every word changed as the shader says. The
// device's answer about a compute queue apart from the drawing one matches the probe's. Runs where
// Dawn draws on Vulkan (lavapipe in the container, which has one queue family: the dispatches run
// on the drawing queue there); elsewhere it returns at once. A dispatch also writes an image made
// for compute, which reads back pixel for pixel: a pass computed on the side for Dawn's frame.
//
// ge:summary Tests for async compute on the native Vulkan side device: dispatches and tickets
// ge:keywords test gpu native-side-path vulkan async-compute compute_pipeline dispatch ticket
// ge:skill gpu testing
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu_support.hpp"
#include "gpu_vulkan_side_compute_shader.hpp"

namespace {

using ge::gpu::VulkanSide;

std::vector<uint8_t> words(const std::vector<uint32_t>& v) {
  std::vector<uint8_t> out(v.size() * 4);
  std::memcpy(out.data(), v.data(), out.size());
  return out;
}

std::vector<uint8_t> push(uint32_t add, uint32_t count) {
  std::vector<uint8_t> out(8);
  std::memcpy(out.data(), &add, 4);
  std::memcpy(out.data() + 4, &count, 4);
  return out;
}

}  // namespace

TEST(two_dispatches_in_flight_end_by_their_tickets_with_every_word_computed) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side) return;
  CHECK(side->async_compute() == side->caps().async_compute);

  constexpr uint32_t kCount = 1000;  // not a multiple of the 64-wide workgroup: the tail is guarded
  std::vector<uint32_t> a(kCount + 24), b(kCount + 24);
  for (uint32_t i = 0; i < a.size(); ++i) {
    a[i] = i;
    b[i] = 7 * i + 1;
  }
  const VulkanSide::BufferId buf_a = side->make_buffer(words(a), &why);
  const VulkanSide::BufferId buf_b = side->make_buffer(words(b), &why);
  CHECK(buf_a != 0 && buf_b != 0);
  VulkanSide::MeshInputs inputs;
  inputs.storage_buffers = 1;
  inputs.push_bytes = 8;
  const VulkanSide::PipelineId pipeline =
      side->compute_pipeline(ge::test::kSideScaleSpirv, &why, inputs);
  CHECK(pipeline != 0);
  if (pipeline == 0) return;

  const uint32_t groups[3] = {(kCount + 63) / 64, 1, 1};
  const VulkanSide::BufferId only_a[1] = {buf_a};
  const VulkanSide::BufferId only_b[1] = {buf_b};
  const VulkanSide::Ticket ta = side->dispatch(pipeline, groups, &why, only_a, push(5, kCount));
  const VulkanSide::Ticket tb = side->dispatch(pipeline, groups, &why, only_b, push(11, kCount));
  CHECK(ta != 0 && tb != 0 && ta != tb);
  CHECK(side->finish(tb, &why));
  CHECK(side->finish(ta, &why));
  CHECK(side->finish(ta, &why));  // finishing an ended ticket again returns at once

  std::vector<uint8_t> out;
  CHECK(side->read_buffer(buf_a, &out, &why));
  std::vector<uint32_t> ra(out.size() / 4);
  std::memcpy(ra.data(), out.data(), ra.size() * 4);
  CHECK(side->read_buffer(buf_b, &out, &why));
  std::vector<uint32_t> rb(out.size() / 4);
  std::memcpy(rb.data(), out.data(), rb.size() * 4);
  CHECK(ra.size() >= a.size() && rb.size() >= b.size());
  uint32_t wrong = 0;
  for (uint32_t i = 0; i < a.size(); ++i) {
    const uint32_t want_a = i < kCount ? (a[i] * 3) + 5 : a[i];
    const uint32_t want_b = i < kCount ? (b[i] * 3) + 11 : b[i];
    if (ra[i] != want_a || rb[i] != want_b) ++wrong;
  }
  CHECK(wrong == 0);
}

TEST(a_dispatch_that_does_not_match_its_pipeline_is_refused_with_a_reason) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side) return;
  VulkanSide::MeshInputs inputs;
  inputs.storage_buffers = 1;
  inputs.push_bytes = 8;
  const VulkanSide::PipelineId pipeline =
      side->compute_pipeline(ge::test::kSideScaleSpirv, &why, inputs);
  CHECK(pipeline != 0);
  const uint32_t groups[3] = {1, 1, 1};
  why.clear();
  CHECK(side->dispatch(pipeline, groups, &why) == 0);  // no buffer, no push constants
  CHECK(!why.empty());
  why.clear();
  CHECK(!side->finish(42, &why));
  CHECK(!why.empty());
}

TEST(a_dispatch_writes_a_compute_image_that_reads_back_pixel_for_pixel) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side) return;
  constexpr uint32_t kW = 40,
                     kH = 20;  // not multiples of the 8 by 8 workgroup: the edge is guarded
  const VulkanSide::ImageId image = side->make_image(kW, kH, &why, ge::gpu::SideImageUse::compute);
  const VulkanSide::ImageId drawn = side->make_image(kW, kH, &why);
  const VulkanSide::BufferId tint = side->make_buffer(words({0x00C80000u}), &why);  // blue 200
  CHECK(image != 0 && drawn != 0 && tint != 0);
  VulkanSide::MeshInputs inputs;
  inputs.storage_buffers = 1;
  inputs.storage_images = 1;
  const VulkanSide::PipelineId pipeline =
      side->compute_pipeline(ge::test::kSideFillSpirv, &why, inputs);
  CHECK(pipeline != 0);
  if (pipeline == 0 || image == 0) return;

  const float grey[4] = {0.5f, 0.5f, 0.5f, 1.0f};
  CHECK(side->clear(image, grey, &why));  // drawn on first: the dispatch takes it over after
  const uint32_t groups[3] = {(kW + 7) / 8, (kH + 7) / 8, 1};
  const VulkanSide::BufferId buffers[1] = {tint};
  const VulkanSide::ImageId images[1] = {image};
  const VulkanSide::Ticket t = side->dispatch(pipeline, groups, &why, buffers, {}, images);
  CHECK(t != 0);
  CHECK(side->finish(t, &why));

  std::vector<uint8_t> rgba;
  CHECK(side->read_back(image, &rgba, &why));
  CHECK(rgba.size() == size_t{kW} * kH * 4);
  if (rgba.size() != size_t{kW} * kH * 4) return;
  uint32_t wrong = 0;
  for (uint32_t y = 0; y < kH; ++y) {
    for (uint32_t x = 0; x < kW; ++x) {
      const uint8_t* p = &rgba[(size_t{y} * kW + x) * 4];
      if (p[0] != x || p[1] != y || p[2] != 200 || p[3] != 255) ++wrong;
    }
  }
  CHECK(wrong == 0);

  // An image made for drawing is refused, with a reason.
  const VulkanSide::ImageId wrong_kind[1] = {drawn};
  why.clear();
  CHECK(side->dispatch(pipeline, groups, &why, buffers, {}, wrong_kind) == 0);
  CHECK(!why.empty());
}
