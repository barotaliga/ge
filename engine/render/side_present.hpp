// THE FRAME ON THE NATIVE PRESENTER (M105m): a frame Dawn drew shown by the Vulkan side device's
// own swap chain (gpu/native/vulkan_side.hpp's presenter) instead of Dawn's surface, so a feature
// that needs the moment of the present (the vendors' latency marks, frame generation, HDR on
// Vulkan) has it.
//
// Two routes, picked once when it is made:
// - shared: where Dawn and the side device share images (`can_share`), the frame is copied into
//   the shared side image inside Dawn's queue, the image is given back and presented; no host copy.
// - host copy: where they cannot (lavapipe, a driver with no exportable semaphores), the frame is
//   read back to host memory (`gpu::Readback`, waited for) and written into the side image
//   (`write_image`), then presented. A stall each frame, so it is the fallback that proves the
//   presenter shows Dawn's frame; 8-bit only (an HDR frame on this route is refused).
//
// The frame's moments around it: `latency_sleep` before the player's input is read,
// `latency_mark` at the frame's marks, `present_side` marks its own present (Reflex), all no-ops
// on a presenter without Reflex or Anti-Lag.
//
// ge:summary A frame Dawn drew shown by the Vulkan side device's own swap chain (native presenter)
// ge:keywords render native-presenter side-path native-side-path vulkan present swapchain
// ge:keywords shared-image host-copy write_image make_side_present present_side
// ge:skill render gpu
// ge:test tests/render_side_present_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/target.hpp"
#include "platform/window.hpp"

namespace ge::render {

struct SidePresent {
  gpu::VulkanSide* side = nullptr;
  gpu::VulkanSide::PresenterId presenter = 0;
  gpu::VulkanSide::ImageId image = 0;  // the side image the frame reaches the presenter as
  uint32_t width = 0, height = 0;      // the frame's size (the swap chain scales it to its own)
  bool shared = false;                 // the route: shared image, else host copy
  gpu::Readback readback;              // host copy: the frame read back
  gpu::Image pixels;                   // host copy: its pixels, reused each frame
};

// The presenter on `window` (`Kind::none`: a headless surface, for tests) and the side image a
// `width` by `height` frame reaches it as. False with `why` in a player's words where the side
// device cannot present.
bool make_side_present(gpu::Device& device, gpu::VulkanSide& side,
                       const platform::NativeWindow& window, uint32_t width, uint32_t height,
                       bool vsync, bool low_latency, SidePresent& out, std::string* why);

// `frame` (Dawn's, RGBA8 or BGRA8, the size made for) shown by the side presenter, after Dawn's
// queue has the commands that drew it. With `shown`, the presented pixels in RGBA order (a test's).
bool present_side(gpu::Device& device, SidePresent& sp, const gpu::Target& frame, std::string* why,
                  std::vector<uint8_t>* shown = nullptr);

}  // namespace ge::render
