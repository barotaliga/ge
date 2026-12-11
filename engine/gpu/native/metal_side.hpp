// THE NATIVE SIDE PATH'S METAL DEVICE (M105m; docs/rendering.md § What Dawn does not reach): the
// Mac's half of the side path, the same contract as the Vulkan device (`vulkan_side.hpp`). A Metal
// device on the GPU Dawn draws on, for the passes Dawn cannot draw (mesh shaders, rasterization
// rate maps, MetalFX). What it draws reaches Dawn's frame as an IOSurface: the side path allocates
// the surface, draws into a texture over it, and hands it over; Dawn imports the surface (`share`)
// and reads it like any texture, with no copy.
//
// THE EXCHANGE, each frame: the side path draws (its command buffer signals a shared event),
// `share` hands the surface to Dawn (the event imported as a shared fence Dawn waits on), Dawn's
// frame reads it, `give_back` ends Dawn's access (its end-of-access fences are shared events the
// side path's next command buffer waits on). The side path's own command buffers still wait until
// completed.
//
// Built only on Apple platforms (metal-cpp, cmake/MetalCpp.cmake); elsewhere `open` answers that
// this build has none.
//
// ge:summary Native Metal device beside Dawn: IOSurface images it draws, shared with Dawn's frame
// ge:keywords gpu native-side-path metal metal-cpp iosurface shared-event shared-texture-memory
// ge:keywords mesh-shaders draw_mesh rasterization-rate-map metalfx metal_side give_back
// ge:skill gpu
// ge:test tests/gpu_metal_side_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/native_caps.hpp"

namespace ge::gpu {

class MetalSide {
 public:
  ~MetalSide();
  MetalSide(const MetalSide&) = delete;
  MetalSide& operator=(const MetalSide&) = delete;

  // A device on the GPU `dawn` draws on, with one command queue. nullptr with `why` in a player's
  // words where this is not a Metal build or there is no Metal device.
  static std::unique_ptr<MetalSide> open(const Device& dawn, std::string* why);

  // What the GPU offers past Dawn (`probe_metal`'s answer for the same device).
  const NativeCaps& caps() const;

  // Whether an image drawn here can be used by `dawn`'s frame: Dawn has the IOSurface texture and
  // the shared event features (every Metal device Dawn opens has both).
  bool can_share(const Device& dawn) const;

  // An RGBA8 image over an IOSurface, which the side path draws and Dawn may import (0 is none).
  using ImageId = uint32_t;
  ImageId make_image(uint32_t width, uint32_t height, std::string* why);

  // Fill the image with one colour (linear 0..1) and wait for it.
  bool clear(ImageId image, const float rgba[4], std::string* why);

  // A mesh-shader pipeline (no object stage yet) drawing into one RGBA8 target, from Metal Shading
  // Language source holding the mesh function `side_mesh` and the fragment function
  // `side_fragment`. Each workgroup runs `kMeshThreads` threads. 0 with `why` on a GPU without mesh
  // shaders or when the compiler refuses the source.
  using PipelineId = uint32_t;
  static constexpr uint32_t kMeshThreads = 32;
  PipelineId mesh_pipeline(std::string_view msl, std::string* why);

  // Clear the image to `clear_rgba`, draw `groups` mesh workgroups of `pipeline` over it, and wait.
  bool draw_mesh(ImageId image, PipelineId pipeline, uint32_t groups, const float clear_rgba[4],
                 std::string* why);

  // The image's pixels read back on the side path (RGBA8, row after row).
  bool read_back(ImageId image, std::vector<uint8_t>* rgba, std::string* why);

  // The image handed to Dawn: a Dawn texture over the same IOSurface (imported at the first share,
  // the same texture after), access begun behind the side path's last signal. A null texture with
  // `why` when Dawn refuses it.
  wgpu::Texture share(ImageId image, Device& dawn, std::string* why);
  // The image back from Dawn (its access ended) for the side path to draw again; the side path's
  // next command buffer on it waits on Dawn's end-of-access events.
  bool give_back(ImageId image, Device& dawn, std::string* why);

  struct Impl;

 private:
  explicit MetalSide(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

// The Metal device's capabilities (the probe's answer on Apple platforms; `probe_native` calls it
// there): mesh shaders (Metal 3), rasterization rate maps (vrs_image), shared IOSurfaces and
// events. `probed` false with `why` where there is no Metal device or the build has none.
NativeCaps probe_metal();

}  // namespace ge::gpu
