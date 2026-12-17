// A 46 MAP'S FRAME SHOWN AS IT IS MADE: the debugging lines a material draw lays over its own
// frame, and the count of what it painted. These are the classic picture's cheats `r_showtris`,
// `r_shownormals` and `r_measureOverdraw`.
//
// - **Triangle edges** (`MaterialView::show_tris`): every triangle a frame's draw covered (the
//   map's surfaces in sight, its doors and lifts where they stand, the meshes, the sprites; not
//   the sky, painted round the eye), its three edges in white, over everything, never hidden by a
//   wall. A surface drawn in several stages has its edges drawn once.
// - **Normals** (`show_normals`): from each vertex of those draws, a white line two units long
//   along its normal, over everything too.
// - **Overdraw** (`measure_overdraw`): how many times the frame's pixels were painted, on
//   average: the screen area every draw's triangles cover (a culled face counts nothing, each
//   stage counts again), over the screen's own area (`MaterialDraw::overdraw`).
//
// Both are worked out on the CPU from the draws the frame staged, in map units (a vertex's shape
// change by its material is not followed), and drawn in one call of lines after the frame's own,
// in the same pass. Nothing is worked out or drawn while all three are off.
//
//   create_material_lines(device, pipelines, lines, colour_format, depth_format);   // at load
//   gather_material_lines(draw, view, rows, &points, &overdraw);                   // a frame
//   prepare_material_lines(device, lines, points, rows, white);
//   encode_material_lines(lines, pipelines, pass);
//
// ge:summary A 46 map's frame shown as made: triangle edges, normals, overdraw (r_showtris...)
// ge:keywords material lines r_showtris r_shownormals r_measureoverdraw show-tris wireframe
// ge:keywords normals overdraw debug-view create_material_lines gather_material_lines
// ge:keywords prepare_material_lines encode_material_lines
// ge:skill brush render
// ge:test tests/brush_material_lines_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"

namespace ge::brush::app {

// The most line ends a frame draws: past them the rest is left out.
constexpr uint32_t kMostLinePoints = 1u << 21;

struct MaterialLines {
  bool made = false;
  uint32_t pipeline = 0;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  wgpu::Buffer block;   // the rows to clip space and the lines' colour
  wgpu::Buffer points;  // three floats a line end, two ends a line
  uint32_t room = 0;    // line ends `points` holds
  uint32_t count = 0;   // line ends the frame draws
};

// The pipeline, for a pass over `colour` and `depth` (the depth is neither read nor written;
// Undefined: a pass with no depth).
void create_material_lines(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialLines& lines,
                           wgpu::TextureFormat colour, wgpu::TextureFormat depth);
// The frame's line ends (map units, three floats each) written, with the rows from map units
// to clip space and the lines' brightness (`white`, 1 in the classic picture).
void prepare_material_lines(gpu::Device& device, MaterialLines& lines,
                            const std::vector<float>& points, const float rows[4][4], float white);
// The lines into a pass the caller opened (none when the frame has none).
void encode_material_lines(const MaterialLines& lines, const gpu::PipelineSet& pipelines,
                           wgpu::RenderPassEncoder& pass);

// The part of a picture a triangle covers, its corners in clip space (x, y, z, w): 0 when it
// lies wholly off the picture or behind the eye; its facing, counter-clockwise on the picture
// being the front, in `front`. The picture is 1 in all.
double clip_triangle_cover(const float a[4], const float b[4], const float c[4], bool* front);

}  // namespace ge::brush::app
