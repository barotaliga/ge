// A MATERIAL'S OWN STAGES PLAYED OVER THE MODERN FRAME. The modern look draws a 46 map one
// picture a surface under the engine's light (bsp_draw.hpp over brush/material_face.hpp), and a
// surface with no picture has nothing to show there: a flame, a beam of light, a teleporter's
// glow, a mark laid over a wall, a plain colour. A surface with a picture loses what its later
// stages add to it: a lamp's glow that pulses, an energy scrolling over a pad, a shine. Those
// are drawn here the way the classic
// picture draws them, stage by stage (material_draw.hpp), INTO the modern frame: after its
// surfaces, tested against their depth, each stage's colour turned into light at the frame's
// white (material_scene.hpp's `over_parts`) so the frame's bloom and tone curve take them as
// they take everything else. A map's own sky (its far box and cloud layers) is played the same
// way, at the far plane, where the frame's surfaces left the depth clear.
//
//   OverDraw over;
//   // the frame's own pictures made without the light played here:
//   //   material_pictures(map, book, files, true)
//   const std::vector<uint32_t> only = textures_played_over(map, book, files, true);
//   open_over(device, pipelines, map, book, pictures, look, only, over, &why);   // at load
//   pipelines.finish(device);
//   // a frame, after the frame's own surfaces are encoded:
//   prepare_over(device, over, eye, uniforms, options.brightness);
//   encode_over(device, over, pipelines, rec, encoder, targets, frame_group);
//
// - **Only the textures asked for** are in its scene (`build_material_scene`'s `only`), so the
//   pictures the modern scene already holds are not read twice.
// - **The frame's white** is a number only the frame's shaders can work out (the sky's light on
//   a white face); `FrameWhite` has it written into one texel a frame, which the stages read.
// - **The frame's own projection** places the stages (`frame_clip_rows`), so their depth is the
//   frame's to within the rounding of two routes; every stage is drawn a hair nearer the eye,
//   and a decal a little more, so a mark on a wall never fights the wall.
//
// ge:summary A 46 map's picture-less materials and its own sky played stage by stage over the modern frame
// ge:keywords material over material-over played-over modern-look additive flame beam glow decal
// ge:keywords own-sky sky-box cloud-layers frame-white open_over prepare_over encode_over
// ge:keywords frame_clip_rows hdr light stage q3
// ge:skill brush render
// ge:test tests/brush_material_over_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {

// One texel holding the frame's white, written each frame.
struct FrameWhite {
  wgpu::Texture texture;
  wgpu::TextureView view;
  uint32_t pipeline = 0;
};
void create_frame_white(gpu::Device& device, gpu::PipelineSet& pipelines, FrameWhite& white);
// After the frame's uniforms and its sky's tables are written for the frame.
void encode_frame_white(const FrameWhite& white, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const render::FrameGroup& frame);

// The rows that take a point in map units, measured from the eye, to the clip space of a frame
// whose block holds `view_proj` (the engine's: metres from the eye, y up, column by column).
void frame_clip_rows(const float view_proj[16], float rows[4][4]);

struct OverDraw {
  MaterialScene scene;
  MaterialDraw draw;
  FrameWhite white;
  float rows[4][4] = {};  // of the frame last prepared
  uint32_t textures = 0;  // of the map, played over
  uint32_t runs = 0;      // the scene's
};

// Everything built at load for the stages `only` marks (a texture of `map` each, a bit a stage:
// brush/material_face.hpp's `textures_played_over`); false, with `why`, when the map has no
// materials. `pipelines.finish` after it.
bool open_over(gpu::Device& device, gpu::PipelineSet& pipelines, const Map& map,
               const MaterialBook& book, const PictureSource& pictures, const MaterialLook& look,
               std::span<const uint32_t> only, OverDraw& over, std::string* why = nullptr);

// A frame's draws for `eye` (the classic picture's eye: map units and degrees, the same eye the
// frame is drawn from, with its fields of view) over the frame whose block is `frame`.
// `white_share`: the share of the frame's white a display value of 1 stands for (bsp_draw.hpp's
// `Options::brightness`). `eye.sight` leaves out what the eye's place cannot see.
void prepare_over(gpu::Device& device, OverDraw& over, const MaterialView& eye,
                  const render::FrameUniforms& frame, double white_share);

// The white's texel, then the draws over `targets`' colour and depth: the pass "material.over".
void encode_over(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                 render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                 const render::FrameTargets& targets, const render::FrameGroup& frame);

}  // namespace ge::brush::app
