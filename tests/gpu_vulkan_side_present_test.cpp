// The native presenter on the Vulkan side device (M105m): a swap chain on a headless surface (the
// container has no window), a side image copied into its next image and presented, the presented
// pixels read back in RGBA order; a swap chain of another size scales the image; wrong ids are
// refused with a reason. Runs where Dawn draws on Vulkan and the driver has headless surfaces
// (lavapipe in the container); elsewhere it returns at once.
//
// ge:summary Tests for the native presenter: the side device's swap chain shows a side image
// ge:keywords test gpu native-side-path native-presenter vulkan swapchain headless-surface
// ge:skill gpu testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu_support.hpp"

namespace {

using ge::gpu::VulkanSide;

bool orange(const std::vector<uint8_t>& px, size_t at) {
  return px[at] == 255 && px[at + 1] >= 127 && px[at + 1] <= 128 && px[at + 2] == 0 &&
         px[at + 3] == 255;
}

}  // namespace

TEST(a_side_image_is_presented_by_the_side_devices_own_swap_chain) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side) return;
  if (d->report.software) CHECK(side->can_present());  // lavapipe has headless surfaces
  if (!side->can_present()) return;
  const VulkanSide::ImageId image = side->make_image(8, 4, &why);
  const float colour[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  CHECK(side->clear(image, colour, &why));

  const VulkanSide::PresenterId presenter =
      side->make_presenter(ge::platform::NativeWindow{}, 8, 4, true, &why);
  CHECK(presenter != 0);
  if (presenter == 0) return;
  const ge::gpu::PresentInfo* info = side->presenter_info(presenter);
  CHECK(info != nullptr && info->width == 8 && info->height == 4 && info->images >= 2);
  CHECK(info->vsync);
  for (int frame = 0; frame < 3; ++frame) {  // more frames than one pass round the swap chain
    std::vector<uint8_t> shown;
    CHECK(side->present(presenter, image, &why, &shown));
    CHECK(shown.size() == size_t{8} * 4 * 4);
    if (shown.size() == size_t{8} * 4 * 4) CHECK(orange(shown, 0) && orange(shown, size_t{31} * 4));
  }
  // The side image is still the side path's: drawn again and presented again.
  const float blue[4] = {0.0f, 0.0f, 1.0f, 1.0f};
  CHECK(side->clear(image, blue, &why));
  std::vector<uint8_t> shown;
  CHECK(side->present(presenter, image, &why, &shown));
  if (shown.size() >= 4) CHECK(shown[0] == 0 && shown[1] == 0 && shown[2] == 255);
}

TEST(a_swap_chain_of_another_size_scales_the_image_and_wrong_ids_are_refused) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side || !side->can_present()) return;
  const VulkanSide::ImageId image = side->make_image(8, 4, &why);
  const float colour[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  CHECK(side->clear(image, colour, &why));
  const VulkanSide::PresenterId presenter =
      side->make_presenter(ge::platform::NativeWindow{}, 32, 16, false, &why);
  CHECK(presenter != 0);
  if (presenter == 0) return;
  std::vector<uint8_t> shown;
  CHECK(side->present(presenter, image, &why, &shown));
  CHECK(shown.size() == size_t{32} * 16 * 4);
  if (shown.size() == size_t{32} * 16 * 4) CHECK(orange(shown, size_t{16 * 8 + 20} * 4));

  why.clear();
  CHECK(!side->present(presenter + 1, image, &why));
  CHECK(!why.empty());
  CHECK(!side->present(presenter, image + 1, &why));
  CHECK(side->presenter_info(presenter + 1) == nullptr);
}

TEST(an_hdr_frame_is_shown_in_scrgb_where_the_window_has_it_and_clamped_where_not) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side || !side->can_present()) return;
  const VulkanSide::ImageId image = side->make_image(8, 4, &why, ge::gpu::SideImageUse::hdr);
  CHECK(image != 0);
  const float bright[4] = {2.0f, 0.5f, 0.25f, 1.0f};  // red twice SDR white
  CHECK(side->clear(image, bright, &why));
  std::vector<uint8_t> raw;
  CHECK(side->read_back(image, &raw, &why));
  CHECK(raw.size() == size_t{8} * 4 * 8);  // half floats: 2.0 is 0x4000
  if (raw.size() >= 8) CHECK(raw[0] == 0x00 && raw[1] == 0x40 && raw[2] == 0x00 && raw[3] == 0x38);

  const VulkanSide::PresenterId presenter =
      side->make_presenter(ge::platform::NativeWindow{}, 8, 4, true, &why, true);
  CHECK(presenter != 0);
  if (presenter == 0) return;
  const ge::gpu::PresentInfo* info = side->presenter_info(presenter);
  std::vector<uint8_t> shown;
  CHECK(side->present(presenter, image, &why, &shown));
  if (info->colour == ge::gpu::PresentColour::scrgb) {
    CHECK(shown == raw);  // brighter than white kept for the display
  } else {
    // An 8-bit window: red clamped at white, the rest kept (0.5 and 0.25 of 255, rounded).
    CHECK(shown.size() == size_t{8} * 4 * 4);
    if (shown.size() >= 4) {
      CHECK(shown[0] == 255 && shown[3] == 255);
      CHECK(shown[1] >= 127 && shown[1] <= 128 && shown[2] >= 63 && shown[2] <= 64);
    }
  }
  // An HDR image is presented, not drawn into by a mesh pipeline.
  why.clear();
  const float clear[4] = {0, 0, 0, 1};
  CHECK(!side->draw_mesh(image, 1, 1, clear, &why));
  CHECK(!why.empty());
}

TEST(a_low_latency_presenter_paces_with_reflex_where_the_driver_has_it_and_runs_freely_where_not) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side || !side->can_present()) return;
  const VulkanSide::ImageId image = side->make_image(8, 4, &why);
  const float colour[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  CHECK(side->clear(image, colour, &why));
  const VulkanSide::PresenterId presenter =
      side->make_presenter(ge::platform::NativeWindow{}, 8, 4, false, &why, false, true);
  CHECK(presenter != 0);
  if (presenter == 0) return;
  const ge::gpu::PresentInfo* info = side->presenter_info(presenter);
  CHECK(!info->reflex || side->caps().latency == "reflex");
  if (d->report.software) CHECK(!info->reflex);  // lavapipe has no Reflex
  CHECK(!info->anti_lag || side->caps().latency == "anti-lag");
  CHECK(!(info->reflex && info->anti_lag));        // one vendor's pacing at a time
  if (d->report.software) CHECK(!info->anti_lag);  // nor Anti-Lag
  for (int frame = 0; frame < 3; ++frame) {        // a frame's moments, in order
    CHECK(side->latency_sleep(presenter, &why));
    side->latency_mark(presenter, ge::gpu::LatencyMark::simulation_start);
    side->latency_mark(presenter, ge::gpu::LatencyMark::input_sample);
    side->latency_mark(presenter, ge::gpu::LatencyMark::simulation_end);
    side->latency_mark(presenter, ge::gpu::LatencyMark::render_start);
    side->latency_mark(presenter, ge::gpu::LatencyMark::render_end);
    CHECK(side->present(presenter, image, &why));
  }
  why.clear();
  CHECK(!side->latency_sleep(99, &why));
  CHECK(!why.empty());
}
