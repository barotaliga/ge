// MORPH MESHES UNDER THE LIVING LIGHT (render/relight.hpp): the draws of render/morph.hpp lit by
// the lamps their figure sees, and drawn from those lamps into the shade tiles that shadow the
// walls, the other figures and themselves. A draw joins in by `MorphDraw::figure`; one without a
// figure is drawn as `draw_morph` draws it.
//
// A frame: prepare_morph, prepare_relight, prepare_morph_shades; encode_relight,
// encode_morph_shades; then the opaque pass with draw_morph_living in draw_morph's place.
//
// ge:summary Morph figures under the living light: lit by the lamps they see, cast into their tiles
// ge:keywords morph relight living-light figure shade-tile cast create_morph_living
// ge:keywords draw_morph_living
// ge:keywords encode_morph_shades figure-shadow self-shadow
// ge:skill render
// ge:test tests/render_relight_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "render/morph.hpp"
#include "render/relight.hpp"

namespace ge::render {

inline constexpr uint32_t kMorphCasts = 256;  // draws into the shade tiles a frame

struct MorphLiving {
  wgpu::Buffer casts;
  wgpu::BindGroupLayout casts_layout, none_layout;
  wgpu::BindGroup casts_group, none_group;
  uint32_t p_draw = 0, p_blend = 0, p_shade = 0, p_flakes = 0;
  uint32_t p_material = 0, p_material_blend = 0;  // a skin with a material (MorphDraw::material)
  struct Cast {
    uint32_t pair, draw;  // into Relight::pairs, and the staged draws
  };
  std::vector<Cast> staged;  // this frame's, a pair's together
};

// The pipelines, after create_morph and create_relight.
void create_morph_living(gpu::Device& device, gpu::PipelineSet& pipelines, MorphLiving& living,
                         const Morph& morph, const wgpu::BindGroupLayout& frame,
                         const Relight& relight);
// Which solid draw goes into which pair's tile this frame.
void prepare_morph_shades(gpu::Device& device, MorphLiving& living, const Morph& morph,
                          const Relight& relight);
// The pass "relight.shades": the tiles cleared and the figures drawn into them.
void encode_morph_shades(const MorphLiving& living, const Morph& morph, const Relight& relight,
                         const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame);
// The draws into a pass over the frame's targets (draw_morph under the living light).
void draw_morph_living(const MorphLiving& living, const Morph& morph, const Relight& relight,
                       const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::RenderPassEncoder& pass, const wgpu::BindGroup& frame);

}  // namespace ge::render
