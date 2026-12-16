// THE NATIVE SIDE PATH'S DIRECT3D 12 DEVICE (M105m; docs/rendering.md § What Dawn does not reach):
// the Windows half of the side path, the same contract as the Vulkan and Metal devices
// (`vulkan_side.hpp`, `metal_side.hpp`). A D3D12 device on the adapter Dawn draws on, for the
// passes Dawn cannot draw (mesh shaders, shading rate tiers, its own compute queue). What it draws
// reaches Dawn's frame as a texture behind a DXGI shared handle: the side path creates it in a
// shared heap, draws into it, and hands it over; Dawn opens the handle (`share`) and reads it like
// any texture, with no copy.
//
// THE EXCHANGE, each frame: the side path draws (its queue signals a shared fence, one value a
// submit), `share` hands the texture to Dawn behind that value (the fence opened by Dawn from its
// shared handle), Dawn's frame reads it, `give_back` ends Dawn's access (Dawn's end-of-access
// fences opened here, the side path's next submit on the texture waits on their values). The side
// path's own submits still wait until they end.
//
// A VENDOR'S UPSCALER (M105k): `upscale` hands one frame drawn small (its colour, depth and motion)
// to an upscaler the device opened (DLSS, XeSS: gpu/native/vendor_upscaler.hpp, linked only into
// MPL programs), which writes it at the shown size, as on the Vulkan side device.
//
// Built only on Windows (d3d12.lib and dxgi.lib); elsewhere `open` answers that this build has
// none.
//
// ge:summary Native Direct3D 12 device beside Dawn: textures it draws, shared with Dawn's frame
// ge:keywords gpu native-side-path d3d12 direct3d-12 dxgi-shared-handle shared-fence d3d12_side
// ge:keywords shared-texture-memory mesh-shaders variable-rate-shading give_back windows
// ge:keywords shading-rate-image rate_tile make_rate_image d3dcompiler hlsl upscale dlss xess
// ge:skill gpu
// ge:test tests/gpu_d3d12_side_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/native_caps.hpp"

namespace ge::gpu {

class D3D12Side {
 public:
  ~D3D12Side();
  D3D12Side(const D3D12Side&) = delete;
  D3D12Side& operator=(const D3D12Side&) = delete;

  // A device on the adapter `dawn` draws on (matched by its vendor and device ids), with one
  // direct queue. nullptr with `why` in a player's words where this is not a Windows build, the
  // adapter is not found, or it has no Direct3D 12.
  static std::unique_ptr<D3D12Side> open(const Device& dawn, std::string* why);

  // What the adapter offers past Dawn (`probe_d3d12`'s answer for the same adapter).
  const NativeCaps& caps() const;

  // Whether a texture drawn here can be used by `dawn`'s frame: Dawn has the DXGI shared handle
  // texture and fence features (every D3D12 device Dawn opens has both).
  bool can_share(const Device& dawn) const;

  // A texture in a shared heap, which the side path draws and Dawn may open (0 is none), of `use`'s
  // format: RGBA8 (draw, compute), RGBA16F (hdr), R32F (depth) or RG16F (motion). Compute and HDR
  // images also take unordered-access writes (a vendor's upscaler writes its output into one).
  using ImageId = uint32_t;
  ImageId make_image(uint32_t width, uint32_t height, std::string* why,
                     SideImageUse use = SideImageUse::draw);

  // Fill the texture with one colour (linear 0..1) and wait for it.
  bool clear(ImageId image, const float rgba[4], std::string* why);

  // The texture's texels read back on the side path, row after row, as stored (RGBA8: 4 bytes a
  // pixel; RGBA16F 8; R32F and RG16F 4).
  bool read_back(ImageId image, std::vector<uint8_t>* rgba, std::string* why);

  // DRAWS (M105l): a pipeline from HLSL source with `vs_main` and `ps_main` and no inputs or
  // resources (the vertices from SV_VertexID), compiled at run time by the system's shader
  // compiler (d3dcompiler_47.dll, shader model 5.1) into an RGBA8 triangle-list pipeline. 0 with
  // `why` when the source does not compile.
  using PipelineId = uint32_t;
  PipelineId pipeline(std::string_view hlsl, std::string* why);

  // SHADING RATES: a whole draw shaded once every 1, 2 or 4 pixels a side (tier 1,
  // `caps().vrs_draw`), or each tile of `rate_tile()` pixels of the screen at its own rate from a
  // rate image (tier 2, `caps().vrs_image`), which then overrides the draw's.
  using RateImageId = uint32_t;
  uint32_t rate_tile() const;  // 0 without tier 2
  // A rate image for a `width` x `height` screen: `sides` holds one side (1, 2 or 4) a tile, row
  // after row, ceil(width / tile) x ceil(height / tile) of them. 0 with `why` without tier 2.
  RateImageId make_rate_image(uint32_t width, uint32_t height, const std::vector<uint8_t>& sides,
                              std::string* why);
  struct Rate {
    uint32_t side = 1;      // the draw's: 1, 2 or 4 pixels a side
    RateImageId image = 0;  // 0: none
  };

  // Clear the image to `clear_rgba`, draw `vertices` vertices of `pipeline` over it at `rate`,
  // and wait. A rate the GPU lacks is refused with `why`, never drawn at full rate unasked.
  bool draw(ImageId image, PipelineId pipeline, uint32_t vertices, const float clear_rgba[4],
            const Rate& rate, std::string* why);

  // A VENDOR'S UPSCALER: `vendor` (a name `caps().vendor_upscalers` lists) makes `job.output` from
  // the small frame, its depth and motion, and waits. False with `why` when this vendor is not
  // running here, an image is of the wrong use or size or is Dawn's, or the vendor refuses it.
  bool upscale(std::string_view vendor, const SideUpscale& job, std::string* why);

  // The texture handed to Dawn: a Dawn texture over the same memory (opened at the first share,
  // the same texture after), access begun behind the side path's last fence value. A null texture
  // with `why` when Dawn refuses it.
  wgpu::Texture share(ImageId image, Device& dawn, std::string* why);
  // The texture back from Dawn (its access ended) for the side path to draw again; the side path's
  // next submit on it waits on Dawn's end-of-access fences.
  bool give_back(ImageId image, Device& dawn, std::string* why);

  struct Impl;

 private:
  explicit D3D12Side(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

// The D3D12 adapter's capabilities (the probe's answer on Windows; `probe_native` calls it there):
// mesh shaders (tier 1), shading rates per draw (tier 1) and per primitive and from an image
// (tier 2), a compute queue of its own, shared textures and fences. The adapter is the one with
// `vendor_id` and `device_id` (0, 0: the first). `probed` false with `why` where there is no
// Direct3D 12 or the build has none.
NativeCaps probe_d3d12(uint32_t vendor_id, uint32_t device_id);

}  // namespace ge::gpu
