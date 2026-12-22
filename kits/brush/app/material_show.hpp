// THE CLASSIC PICTURE SHOWN IN A SURFACE: the picture a 46 map's materials drew
// (material_draw.hpp's `MaterialDraw::colour`, eight bits a channel) copied into a window's
// surface as the display showed it: every channel doubled once for each of the look's display
// bits and stopped at its top (`display_frame`'s rule, on the GPU), then the display's gamma.
// Nothing else touches it, so a surface of the picture's own size holds the picture's own bytes.
//
//   MaterialShow show;
//   create_material_show(device, pipelines, show, surface_format);   // at load
//   bind_material_show(device, show, draw.colour.view);              // when the target is made
//   set_material_show(device, show, scene.look.display_bits, 1.0);   // a frame
//   encode_material_show(show, pipelines, rec, encoder, surface_view);
//
// A surface of another size than the picture's shows it stretched, each pixel mixed from its
// four nearest. Shown in a part of the surface (`ShowBox`), the rest is black.
//
// ge:summary The classic picture copied to a surface: display bits, gamma, the picture's own bytes
// ge:keywords material show material-show classic-picture display-bits overbright gamma surface
// ge:keywords create_material_show bind_material_show set_material_show encode_material_show
// ge:keywords quality-0 window present show-box smaller-view
// ge:skill brush render
// ge:test tests/brush_material_show_test.cpp
#pragma once

#include <cstdint>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {

// A part of the surface, pixels from its top left corner; `w` 0: all of it.
struct ShowBox {
  uint32_t x = 0, y = 0, w = 0, h = 0;
};

struct MaterialShow {
  uint32_t pipeline = 0;
  wgpu::BindGroupLayout layout;
  wgpu::Buffer block;
  wgpu::Sampler sampler;
  wgpu::BindGroup group;  // made by `bind_material_show`
};

// The pass's pipeline for a surface of `format`; `pipelines.finish` after it.
void create_material_show(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialShow& show,
                          wgpu::TextureFormat format);
// The picture it shows from now on (again whenever the picture's target is made anew).
void bind_material_show(gpu::Device& device, MaterialShow& show, const wgpu::TextureView& picture);
// The display's brightening for the frames after: `display_bits` doublings (0 to 8), and its
// `gamma` (1: none; above 1 brightens the middle).
void set_material_show(gpu::Device& device, MaterialShow& show, int display_bits, double gamma);
// The picture into `box` of `target`, every pixel of the target written.
void encode_material_show(const MaterialShow& show, const gpu::PipelineSet& pipelines,
                          render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                          const wgpu::TextureView& target, const ShowBox& box = {});

}  // namespace ge::brush::app
