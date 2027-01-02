// A LOW STAGE (docs/rendering.md § A low stage): a game drawn at a small size of its own, world and
// 2D alike, and shown enlarged pixel by pixel with no smoothing.
//
// - THE SHAPE (`StageShape`): its size, and a pixel's height over its width (1 square; 1.2 for a
// picture
//   of 320 by 200 that filled a screen of four to three). `whole` enlarges by whole numbers only,
//   one across and the nearest fitting one down, so every pixel is as large as the next; else the
//   picture fills the window one way and some pixels are one wider than others. `doubled` shows
//   each even column twice and its neighbour not at all.
// - THE PLACE (`fit_stage`): the middle of the window; the rest is the border's colour.
// - DRAWN INTO like any target: `LowStage::view`, by a palette frame's show, a finished lit frame's
//   post, the 2D pass. Then `encode_low_stage` enlarges it into the window's.
// - `stage_pixel` is the CPU twin, whole numbers throughout, for the mouse and the tests.
//
// ge:summary A low stage: a small picture shown enlarged pixel by pixel, a pixel's shape handed in
// ge:keywords render low-resolution low stage pixel-art upscale nearest integer-scale letterbox
// ge:keywords pixel-aspect 320x200 four-to-three aspect doubled columns low-detail retro
// ge:keywords fit_stage stage_pixel create_low_stage encode_low_stage set_low_stage_window
// ge:skill render
// ge:test tests/render_low_stage_test.cpp
#pragma once

#include <cstdint>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

struct StageShape {
  uint32_t width = 320, height = 200;
  double pixel = 1;  // a pixel's height over its width
  bool whole = false;
  bool doubled = false;
};
struct StageRect {
  uint32_t x = 0, y = 0, w = 0, h = 0;
};
// Where the stage lies in a window. A window too small for one whole pixel each is filled unevenly.
StageRect fit_stage(const StageShape& shape, uint32_t window_w, uint32_t window_h);
// The stage's pixel under the window's pixel (x, y); false in the border.
bool stage_pixel(const StageShape& shape, const StageRect& rect, uint32_t x, uint32_t y,
                 uint32_t* sx, uint32_t* sy);

struct LowStage {
  StageShape shape;
  StageRect rect;
  float border[4] = {0, 0, 0, 1};
  wgpu::Texture picture;  // what the game draws into
  wgpu::TextureView view;
  wgpu::Buffer look;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_show = 0;
};

// The stage's picture, in `format`, and the pipeline into a window of `output`, both plain 8-bit.
void create_low_stage(gpu::Device& device, gpu::PipelineSet& pipelines, LowStage& stage,
                      const StageShape& shape, wgpu::TextureFormat format,
                      wgpu::TextureFormat output);
// The window's size, at a load and when it changes; `whole` and `doubled` may change with it.
void set_low_stage_window(gpu::Device& device, LowStage& stage, uint32_t width, uint32_t height);
void encode_low_stage(const LowStage& stage, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const wgpu::TextureView& out);

}  // namespace ge::render
