// THE NATIVE SIDE PATH'S METAL DEVICE (M105m; docs/rendering.md § What Dawn does not reach): the
// Mac's half of the side path, the same contract as the Vulkan device (`vulkan_side.hpp`). A Metal
// device on the GPU Dawn draws on, for the passes Dawn cannot draw (mesh shaders, rasterization
// rate maps, MetalFX's scalers and frame interpolator: `make_scaler`, `upscale`,
// `make_interpolator`, `interpolate`, in metal_side_fx.cpp). What it draws
// reaches Dawn's frame as an IOSurface: the side path allocates the surface, draws into a texture
// over it, and hands it over; Dawn imports the surface (`share`) and reads it like any texture,
// with no copy.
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
// ge:keywords upscale temporal-scaler spatial-scaler make_scaler variable-rate-shading
// ge:keywords make_rate_map rate_map_size frame-generation frame-interpolator make_interpolator
// ge:keywords interpolate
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

  // An image over an IOSurface, which the side path draws and Dawn may import (0 is none), in one
  // of the formats both read: RGBA8 (Dawn's RGBA8Unorm), RGBA16F (the frame's linear light) or
  // RG16F (screen motion).
  using ImageId = uint32_t;
  enum class Format : uint8_t { rgba8, rgba16f, rg16f };
  ImageId make_image(uint32_t width, uint32_t height, std::string* why,
                     Format format = Format::rgba8);

  // Fill the image with one colour (linear 0..1) and wait for it.
  bool clear(ImageId image, const float rgba[4], std::string* why);

  // A mesh-shader pipeline (no object stage yet) drawing into one RGBA8 target, from Metal Shading
  // Language source holding the mesh function `side_mesh` and the fragment function
  // `side_fragment`. Each workgroup runs `kMeshThreads` threads. 0 with `why` on a GPU without mesh
  // shaders or when the compiler refuses the source.
  using PipelineId = uint32_t;
  static constexpr uint32_t kMeshThreads = 32;
  PipelineId mesh_pipeline(std::string_view msl, std::string* why);

  // RASTERIZATION RATE MAPS (M105l, Metal's variable rate shading): a map over a screen of
  // `width` x `height` whose quality falls, band by band, from 1 (every pixel shaded) toward 0
  // (Metal's coarsest), separately along the columns and along the rows (each list splits its axis
  // into equal bands; an empty list is all 1). A pass drawn with it renders into a smaller physical
  // image, and a resolve pass spreads it back over the screen. 0 with `why` on a GPU without
  // rate maps (`caps().vrs_image`).
  using RateMapId = uint32_t;
  struct RateMapDesc {
    uint32_t width = 0, height = 0;
    std::vector<float> columns, rows;  // quality 0..1 per band, left to right, top to bottom
  };
  RateMapId make_rate_map(const RateMapDesc& desc, std::string* why);
  // The size the map's pass renders at (the physical image), 0 x 0 for no such map.
  void rate_map_size(RateMapId map, uint32_t* width, uint32_t* height) const;

  // Clear the image to `clear_rgba`, draw `groups` mesh workgroups of `pipeline` over it, and wait.
  // With a rate map made for the image's size, the draw shades at the map's rates and is resolved
  // into the image.
  bool draw_mesh(ImageId image, PipelineId pipeline, uint32_t groups, const float clear_rgba[4],
                 std::string* why, RateMapId rate = 0);

  // The image's pixels read back on the side path, row after row in its format (4 bytes a pixel
  // for RGBA8 and RG16F, 8 for RGBA16F).
  bool read_back(ImageId image, std::vector<uint8_t>* rgba, std::string* why);

  // METALFX (M105f): Apple's scalers over side images. A spatial scaler takes the colour alone; a
  // temporal one also the depth and the motion, and keeps its own history. Made for one pair of
  // sizes and formats: a resize makes a new one. 0 with `why` where the GPU has no such scaler
  // (`caps().upscaler`) or MetalFX refuses the sizes.
  using ScalerId = uint32_t;
  struct ScalerDesc {
    bool temporal = true;
    uint32_t in_width = 0, in_height = 0;    // the render size
    uint32_t out_width = 0, out_height = 0;  // the output size
    Format colour = Format::rgba16f;         // the colour image's format (not RG16F)
    Format output = Format::rgba16f;         // the output image's format (not RG16F)
    bool depth_reversed = true;              // 1 at the near plane, 0 at the far (the engine's)
  };
  ScalerId make_scaler(const ScalerDesc& desc, std::string* why);

  // One frame through a scaler. Images are the side path's (given back by Dawn): `colour` at the
  // render size in the scaler's format, `output` at the output size; a temporal scaler also reads
  // `depth` (RGBA8 at the render size: each pixel's 32-bit float depth, its bytes low first, as
  // a Dawn pass packs it, since an IOSurface holds no depth format) and `motion` (RG16F at the
  // render size, scaled by `motion_scale` into render pixels from where each pixel is to where it
  // was last frame, x right, y down: the render size, signed, for motion in uv). The side path
  // waits on Dawn's fences for every image, runs the scaler, and signals the fence `share` hands
  // the output over behind.
  struct UpscaleFrame {
    ImageId colour = 0, depth = 0, motion = 0, output = 0;
    float jitter_x = 0.0f, jitter_y = 0.0f;  // this frame's jitter, render pixels (x right, y down)
    float motion_scale_x = 1.0f, motion_scale_y = 1.0f;
    bool reset = false;  // a cut: the history starts over
  };
  bool upscale(ScalerId scaler, const UpscaleFrame& frame, std::string* why);

  // FRAME GENERATION (M105i): MetalFX's frame interpolator (macOS 26 and iOS 26 on Apple silicon,
  // `caps().frame_gen`) makes the frame halfway between two drawn ones from the newer frame, the
  // one before it, the newer frame's depth and its motion. Made for one size and pair of formats:
  // a resize makes a new one. 0 with `why` where the GPU or the OS has none, or MetalFX refuses.
  using InterpolatorId = uint32_t;
  struct InterpolatorDesc {
    uint32_t width = 0, height = 0;   // every image's size (the output size of the frame)
    Format colour = Format::rgba16f;  // both drawn frames' format (not RG16F)
    Format output = Format::rgba16f;  // the made frame's format (not RG16F)
    bool depth_reversed = true;       // 1 at the near plane, 0 at the far (the engine's)
  };
  InterpolatorId make_interpolator(const InterpolatorDesc& desc, std::string* why);

  // One frame made between `previous` and `colour` into `output`. `depth` and `motion` are the
  // newer frame's, packed and scaled as `UpscaleFrame` says; the camera's planes, vertical field
  // of view (degrees) and aspect let MetalFX place what the motion does not cover, and
  // `delta_time` is the seconds between the two drawn frames. The side path waits on Dawn's fences
  // for every image, runs the interpolator, and signals the fence `share` hands the output over
  // behind.
  struct InterpolateFrame {
    ImageId previous = 0, colour = 0, depth = 0, motion = 0, output = 0;
    float motion_scale_x = 1.0f, motion_scale_y = 1.0f;
    float jitter_x = 0.0f, jitter_y = 0.0f;  // the newer frame's jitter, pixels (x right, y down)
    float delta_time = 1.0f / 60.0f;
    float near_plane = 0.1f, far_plane = 1000.0f;
    float fov_y_degrees = 75.0f, aspect = 16.0f / 9.0f;
    bool reset = false;  // a cut: no history between the two
  };
  bool interpolate(InterpolatorId interpolator, const InterpolateFrame& frame, std::string* why);

  // The image handed to Dawn: a Dawn texture over the same IOSurface (imported at the first share,
  // the same texture after), access begun behind the side path's last signal. A null texture with
  // `why` when Dawn refuses it.
  wgpu::Texture share(ImageId image, Device& dawn, std::string* why);
  // The image back from Dawn (its access ended) for the side path to draw again; the side path's
  // next command buffer on it waits on Dawn's end-of-access events.
  bool give_back(ImageId image, Device& dawn, std::string* why);

  // The GPU time of the side path's command buffers that finished since the last call (ms, from
  // each buffer's GPU start to end; the game renderer's own GPU span does not count them) and how
  // many there were. 0 and 0 where there is no Metal.
  void take_gpu_time(double* ms, uint32_t* buffers);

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
