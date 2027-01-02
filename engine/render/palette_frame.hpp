// A PALETTE FRAME (docs/rendering.md § Palette pictures): a whole picture drawn in palette numbers,
// as games with one palette of 256 colours drew theirs. Nothing in it is a colour until it is
// shown.
//
// - INTO IT go flat faces (`PaletteSurfaces`) and sprites (render/sprites.hpp, the same draws as
// for
//   the lit picture), each pixel a picture's own number taken through a row of the LIGHT TABLE. The
//   row comes of the surface's light and the pixel's distance along the way the eye looks, by a
//   rule the game hands in (render/palette_light.hpp), in bands; or it is the draw's own one row,
//   or one row for the whole view. No texel is smoothed.
// - THE PICTURES are the sprites' atlas: frames of palette numbers with holes (`number_frame`). A
// face
//   repeats its picture both ways and cuts out its holes.
// - SHOWN (`encode_palette_show`) through one of the palettes the game handed in, picked each
// frame, so
//   the whole screen tinted is another palette and costs nothing.
//
// The numbers and the depth are targets of their own, so a game draws this frame in place of the
// lit one. render/palette_light.hpp holds the CPU twins of the light; the `gpu-palette` lab holds
// the whole frame to a twin drawn on the CPU.
//
// ge:summary A palette frame: faces and sprites drawn as palette numbers through a light table
// ge:keywords render palette frame indexed numbers light-table colormap bands 8-bit software-look
// ge:keywords palette-swap tint screen-tint surfaces walls floors unfiltered retro
// ge:keywords create_palette_frame set_palette_light set_palettes prepare_palette_frame
// ge:keywords encode_palette_frame encode_palette_show palette_surfaces
// ge:skill render
// ge:test tests/render_palette_light_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/palette_light.hpp"
#include "render/sprites.hpp"
#include "render/view.hpp"

namespace ge::render {

inline constexpr uint32_t kPaletteRules = 4;  // at once: walls and floors may fall off differently

// A corner of a face, three a triangle, seen from both sides.
struct PaletteVertex {
  float at[3] = {0, 0, 0};  // world, m
  float u = 0, v = 0;       // texels of its picture, v down; past its size the picture repeats
  uint32_t surface = 0;
};
// What faces share, rewritten when it changes (a flickering light, a picture that moves on).
struct PaletteSurface {
  uint32_t picture = 0;  // a frame of the sprites' atlas
  uint32_t table = 0;    // the recolouring table, 0 none
  uint32_t rule = 0, light = 0;
  float shift[2] = {0, 0};  // texels added to u and v
  uint32_t row_plus_1 = 0;  // one row of the light table whatever the distance; 0: by the rule
  uint32_t pad = 0;
};
struct PaletteSurfaces {
  wgpu::Buffer vertices, surfaces;
  wgpu::BindGroup group;
  uint32_t count = 0;  // vertices drawn
};
// Room for so many, made at a load.
void create_palette_surfaces(gpu::Device& device, PaletteSurfaces& faces, uint32_t vertices,
                             uint32_t surfaces);
// A run of them written from `first` on, at any time. `count` grows to hold the vertices.
void write_palette_vertices(gpu::Device& device, PaletteSurfaces& faces, uint32_t first,
                            std::span<const PaletteVertex> vertices);
void write_palette_surfaces(gpu::Device& device, PaletteSurfaces& faces, uint32_t first,
                            std::span<const PaletteSurface> surfaces);

struct PaletteFrame {
  uint32_t width = 0, height = 0;
  wgpu::Texture numbers, under, depth;  // `under`: the numbers' copy a shadow reads
  wgpu::TextureView numbers_view, depth_view;
  wgpu::Buffer view, tables, palettes;
  wgpu::BindGroupLayout layout, show_layout;
  wgpu::BindGroup group, show_group;
  uint32_t p_faces = 0, p_show = 0;
  uint32_t p_sprites[5] = {};  // by SpriteRun::Kind
  uint32_t light_rows = 0, palette_count = 0;
  uint8_t clear = 0;
};
struct PaletteSight {
  int32_t row = -1;      // one row of the light table for everything but shadows; -1: each its own
  uint32_t palette = 0;  // the palette shown
  uint8_t clear = 0;     // the number where nothing is drawn
};

// The pipelines (for the show, into a target of `output`), and targets of `width` x `height`.
// `sprites` are the ones drawn in it, already made.
void create_palette_frame(gpu::Device& device, gpu::PipelineSet& pipelines, PaletteFrame& frame,
                          const Sprites& sprites, uint32_t width, uint32_t height,
                          wgpu::TextureFormat output);
// Targets of another size, at a load.
void size_palette_frame(gpu::Device& device, PaletteFrame& frame, uint32_t width, uint32_t height);
// The light table, 256 numbers a row, and up to kPaletteRules rules; and the palettes, 768 bytes of
// red, green and blue each. At a load.
void set_palette_light(gpu::Device& device, PaletteFrame& frame, std::span<const uint8_t> table,
                       std::span<const PaletteLightRule> rules);
void set_palettes(gpu::Device& device, PaletteFrame& frame, std::span<const uint8_t> palettes);

// This frame's eye and how it sees; the sprites have their own `prepare_sprites`, with the same
// view.
void prepare_palette_frame(gpu::Device& device, PaletteFrame& frame, const FrameView& view,
                           const PaletteSight& sight = {});
// The faces, then the sprites over them, into the cleared frame.
void encode_palette_frame(const PaletteFrame& frame, const PaletteSurfaces& faces,
                          const Sprites& sprites, const gpu::PipelineSet& pipelines,
                          FrameRecorder& rec, wgpu::CommandEncoder& encoder);
// The frame in its palette's colours, over the whole of `out`, a target of its size.
void encode_palette_show(const PaletteFrame& frame, const gpu::PipelineSet& pipelines,
                         FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                         const wgpu::TextureView& out);

}  // namespace ge::render
