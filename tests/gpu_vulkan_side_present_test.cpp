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

using ge::gpu::NativeSurface;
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
      side->make_presenter(NativeSurface{}, 8, 4, true, &why);
  CHECK(presenter != 0);
  if (presenter == 0) return;
  const ge::gpu::PresentInfo* info = side->presenter_info(presenter);
  CHECK(info != nullptr && info->width == 8 && info->height == 4 && info->images >= 2);
  CHECK(info->vsync);
  for (int frame = 0; frame < 3; ++frame) {  // more frames than one pass round the swap chain
    std::vector<uint8_t> shown;
    CHECK(side->present(presenter, image, &why, &shown));
    CHECK(shown.size() == size_t{8} * 4 * 4);
    if (shown.size() == size_t{8} * 4 * 4) CHECK(orange(shown, 0) && orange(shown, 31 * 4));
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
      side->make_presenter(NativeSurface{}, 32, 16, false, &why);
  CHECK(presenter != 0);
  if (presenter == 0) return;
  std::vector<uint8_t> shown;
  CHECK(side->present(presenter, image, &why, &shown));
  CHECK(shown.size() == size_t{32} * 16 * 4);
  if (shown.size() == size_t{32} * 16 * 4) CHECK(orange(shown, (16 * 8 + 20) * 4));

  why.clear();
  CHECK(!side->present(presenter + 1, image, &why));
  CHECK(!why.empty());
  CHECK(!side->present(presenter, image + 1, &why));
  CHECK(side->presenter_info(presenter + 1) == nullptr);
}
