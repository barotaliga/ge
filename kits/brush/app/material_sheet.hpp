// EVERY PICTURE A 46 MAP'S FRAME HOLDS, LAID OUT AS A SHEET in place of the frame: the classic
// picture's `r_showImages`. The pictures a material draw loaded (the scene's, in their order)
// fill a grid of 20 across and 15 down from the top left, each a cell of the frame's size over
// 20 by 15, the first row first; a sheet of more than 300 runs off the bottom. Asked for in
// their own sizes, each shrinks or grows in its cell by its own width and height over 512.
// The frame under the sheet is black.
//
//   create_material_sheet(device, pipelines, sheet, colour_format, depth_format, pair_layout);
//   prepare_material_sheet(device, sheet, sizes, mode);   // a frame (mode 0: none)
//   encode_material_sheet(sheet, pipelines, pass, group_of);
//
// ge:summary Every picture a 46 map's frame holds laid out as a sheet: r_showImages
// ge:keywords material sheet r_showimages show-images pictures sheet debug-view
// ge:keywords create_material_sheet prepare_material_sheet encode_material_sheet sheet_cells
// ge:skill brush render
// ge:test tests/brush_material_lines_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <utility>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"

namespace ge::brush::app {

// A cell of the sheet in clip space (x right, y up, -1..1) and the share of the picture's
// colour shown (0: black).
struct SheetCell {
  float left = 0, top = 0, right = 0, bottom = 0;
  float tint = 1, pad[3] = {};
};

// The sheet's cells: first a black one over the whole frame, then one a picture of `sizes`
// (width, height), in its grid place; `own_sizes` scales each by its size over 512.
std::vector<SheetCell> sheet_cells(std::span<const std::pair<uint32_t, uint32_t>> sizes,
                                   bool own_sizes);

struct MaterialSheet {
  bool made = false;
  uint32_t pipeline = 0;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  wgpu::Buffer cells;
  uint32_t room = 0;   // cells `cells` holds
  uint32_t count = 0;  // cells the frame draws (0: no sheet)
};

// The pipeline, for a pass over `colour` and `depth` (the depth neither read nor written), its
// pictures bound in groups of `pair_layout` (a texture and its sampler, twice; the first read).
void create_material_sheet(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialSheet& sheet,
                           wgpu::TextureFormat colour, wgpu::TextureFormat depth,
                           const wgpu::BindGroupLayout& pair_layout);
// The frame's sheet for pictures of `sizes`: `mode` 0 none, 1 the cells' size, 2 their own.
void prepare_material_sheet(gpu::Device& device, MaterialSheet& sheet,
                            std::span<const std::pair<uint32_t, uint32_t>> sizes, int mode);
// The sheet into a pass the caller opened: `group_of(i)` binds picture i.
void encode_material_sheet(const MaterialSheet& sheet, const gpu::PipelineSet& pipelines,
                           wgpu::RenderPassEncoder& pass,
                           const std::function<const wgpu::BindGroup&(uint32_t)>& group_of);

}  // namespace ge::brush::app
