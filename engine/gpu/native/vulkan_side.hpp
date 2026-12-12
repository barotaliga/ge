// THE NATIVE SIDE PATH'S VULKAN DEVICE (M105m; docs/rendering.md § What Dawn does not reach): a
// VkDevice opened beside Dawn's on the same GPU, for the passes Dawn cannot draw (mesh shaders,
// shading rates, a compute queue of its own). What it draws reaches Dawn's frame as a shared
// image: the side path allocates it with exportable memory, draws into it, and hands it over;
// Dawn imports the memory (`share`) and reads it like any texture, with no copy.
//
// THE EXCHANGE, each frame: the side path draws, `share` hands the image to Dawn (its release
// signals a semaphore Dawn imports as a shared fence and waits on), Dawn's frame reads it,
// `give_back` ends Dawn's access (its fences imported as semaphores the side path's next submit
// waits on). The side path's own submits still wait for its queue to go idle. Dawn's own Vulkan
// backend needs exportable semaphores to submit work on an imported image: a driver without them
// (lavapipe, the container's software Vulkan) imports and begins access but loses the device on the
// first submit, so `can_share` answers false there and the caller keeps the Dawn-only path.
//
// ge:summary Native Vulkan device beside Dawn: images it draws, shared with Dawn's frame
// ge:keywords gpu native-side-path vulkan shared-image external-memory opaque-fd vulkan_side
// ge:keywords shared-texture-memory import begin-access clear read-back mesh-pipeline draw_mesh
// ge:keywords shared-fence semaphore give_back end-access per-frame-exchange
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/native_caps.hpp"

namespace ge::gpu {

class VulkanSide {
 public:
  ~VulkanSide();
  VulkanSide(const VulkanSide&) = delete;
  VulkanSide& operator=(const VulkanSide&) = delete;

  // A device on the GPU `dawn` draws on, with one queue that draws and the extensions that share
  // memory. nullptr with `why` in a player's words where there is no Vulkan, the GPU is not
  // found, or this build has no side path.
  static std::unique_ptr<VulkanSide> open(const Device& dawn, std::string* why);

  // What the GPU offers past Dawn (the probe's answer for the same GPU).
  const NativeCaps& caps() const;

  // Whether an image drawn here can be used by `dawn`'s frame: Dawn has the shared texture feature
  // and the driver has the semaphores Dawn signals on each submit that touches one.
  bool can_share(const Device& dawn) const;

  // An RGBA8 image the side path draws and Dawn may import; its handle (0 is none).
  using ImageId = uint32_t;
  ImageId make_image(uint32_t width, uint32_t height, std::string* why);

  // Fill the image with one colour (linear 0..1) and wait for it: the first pass a test can see.
  bool clear(ImageId image, const float rgba[4], std::string* why);

  // A mesh-shader pipeline (no task stage yet) drawing into one RGBA8 target, from SPIR-V words:
  // the mesh stage's entry `main` and the fragment stage's. 0 with `why` on a GPU without mesh
  // shaders or a driver that refuses the code.
  using PipelineId = uint32_t;
  PipelineId mesh_pipeline(std::span<const uint32_t> mesh, std::span<const uint32_t> fragment,
                           std::string* why);

  // Clear the image to `clear_rgba`, draw `groups` mesh workgroups of `pipeline` over it, and wait.
  bool draw_mesh(ImageId image, PipelineId pipeline, uint32_t groups, const float clear_rgba[4],
                 std::string* why);

  // The image's pixels read back on the side path itself (RGBA8, row after row): a test's check
  // that the native half drew what it was told, before any sharing.
  bool read_back(ImageId image, std::vector<uint8_t>* rgba, std::string* why);

  // The image handed to Dawn: a Dawn texture over the same memory (imported at the first share,
  // the same texture after), access begun, ready to sample or copy. Where both sides have shared
  // semaphores the hand-over is fenced: the side path's release signals a semaphore Dawn imports
  // as a shared fence and waits on. A null texture with `why` when Dawn refuses it.
  wgpu::Texture share(ImageId image, Device& dawn, std::string* why);
  // The image back from Dawn (its access ended) for the side path to draw again, the next frame's
  // half of the exchange: Dawn's end-of-access fences become semaphores the side path's next
  // submit on the image waits on; a fence it cannot import is waited out on Dawn's queue instead.
  bool give_back(ImageId image, Device& dawn, std::string* why);

  struct Impl;

 private:
  explicit VulkanSide(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace ge::gpu
