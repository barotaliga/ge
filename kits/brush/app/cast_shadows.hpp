// THE SHADOWS BODIES CAST ON THE CLASSIC PICTURE: a mesh that is not the map darkens whatever
// lies behind it, away from the light it stands in, each pixel once however many shadows meet on
// it. A game asks for them in two steps: `MeshRoom::casts` at load (the pipelines; a draw made
// without it casts none) and `MaterialView::cast` on a frame (off unless set). A frame that casts
// nothing encodes nothing.
//
// - **What casts** (`PlacedMesh::cast`): every mesh of one body carries the body's number, 0 none.
//   Of those, a mesh throws a shadow when its material sorts opaque, it lies in no fog volume and
//   the view shows it. A body whose box is wholly off the view's picture throws none, even where
//   its shadow would reach into it.
// - **The shadow's sides** (`add_cast_edges`): every triangle turned away from the light
//   (`PlacedMesh::light_from`, in the mesh's own axes) is part of the body's far side. An edge that
//   side ends at, one no second such triangle runs the other way, is swept `CastRules::reach` of
//   the mesh's own units away from the light: one four-cornered side, open at both ends. An edge
//   two vertices share by place and not by number is an end too, on both of its triangles, and its
//   two sides cancel.
// - **A crowded batch casts nothing** (`CastRules::batch`): a body's meshes are put together until
//   one more would bring them to that many vertices (or six times as many indices); a batch that
//   comes to half of it or more is left out. A detailed figure so throws the shadow of its lesser
//   parts, and a whole one once it is far enough off to be drawn by fewer vertices.
// - **What lies in shadow** is counted at each pixel: the sides facing the eye that stand before
//   the surface there count up, those turned from it down, body after body, never under 0 nor over
//   255. The count is a picture of its own (R8Unorm: one side is 1/255) tested against the view's
//   finished depth, so the picture's own depth and pipelines are as without shadows. An eye inside
//   a shadow reads it inside out, as the count begins at the eye.
// - **The pixels that count** are multiplied by `CastRules::dim`, once, after everything else the
//   view draws. The view through a portal or a mirror casts its own before the frame goes over it.
//
// ge:summary Shadows bodies cast on a 46 map's classic picture: silhouette sides, the count, the dim
// ge:keywords cast-shadows stencil-shadow shadow-volume silhouette cg_shadows add_cast_edges
// ge:keywords stage_cast_view encode_cast_shadows CastRules caster depth-pass quality-0
// ge:skill brush render
// ge:test tests/brush_cast_shadows_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"

namespace ge::brush::app {

struct MaterialScene;
struct PlacedMesh;
struct SceneSight;

// How a view's bodies cast (MaterialView::cast).
struct CastRules {
  bool on = false;
  float reach = 512;      // how far a side is swept, in the body's own units
  float dim = 0.6f;       // what a pixel in shadow keeps
  uint32_t batch = 1000;  // the vertices a body's meshes are put together under; half casts none
};

// One side of a shadow, in the map's axes: the edge it starts at and the way it is swept.
struct CastSide {
  float from[3], to[3], sweep[3];
};

// The sides `mesh` throws under `rules`, added to `out` (map units). Its material, fog and body
// are not looked at.
void add_cast_edges(const PlacedMesh& mesh, const CastRules& rules, std::vector<CastSide>* out);

// The first side and how many, of each body's batch that casts.
struct CastRun {
  uint32_t first = 0, count = 0;
};

// A view as the shader reads it.
struct CastBlock {
  float clip[16];  // map units to clip space, column by column
  float keep[4];   // drawn where a point's dot with it, less its fourth, is not negative
  float dim[4];    // [0] what a pixel in shadow keeps
};

struct CastShadows {
  bool made = false;
  // Pipelines, [mirrored]: the sides facing the eye, those turned from it; and the dimming.
  uint32_t up[2] = {}, down[2] = {};
  uint32_t dim = 0;
  wgpu::BindGroupLayout view_layout, count_layout;
  wgpu::Buffer blocks[2];  // [0] the frame's own view, [1] the view through a portal
  wgpu::BindGroup groups[2];
  wgpu::Buffer sides;
  uint32_t room = 0;  // sides the buffer holds
  gpu::Target count;  // made on the first frame that casts, and again at another size
  wgpu::BindGroup count_group;
  // A frame's: every view's sides, and each view's batches.
  std::vector<CastSide> staged;
  std::vector<CastRun> runs[2];
  CastBlock views[2] = {};
  bool mirrored[2] = {};
};

// One view, for `stage_cast_view`: which of the two it is, its rows from map units to clip space,
// the plane nothing behind is drawn, whether a mirror turned it round, and its picture's planes.
struct CastView {
  uint32_t view = 0;
  const float (*rows)[4] = nullptr;
  const float* keep = nullptr;
  bool mirrored = false;
  const SceneSight* sight = nullptr;
};

void create_cast_shadows(gpu::Device& device, gpu::PipelineSet& pipelines, CastShadows& cast,
                         wgpu::TextureFormat colour, wgpu::TextureFormat depth);
// The frame begun: nothing cast yet.
void clear_cast_shadows(CastShadows& cast);
// What a view's meshes cast, gathered (nothing when `rules` are off or the draw casts none).
void stage_cast_view(CastShadows& cast, const CastRules& rules, const MaterialScene& scene,
                     std::span<const PlacedMesh> meshes, const CastView& view);
// The frame's sides and views written, once every view is staged.
void send_cast_shadows(gpu::Device& device, CastShadows& cast);
// View `view`'s shadows over `colour`, against the depth it left in `depth`.
void encode_cast_shadows(gpu::Device& device, CastShadows& cast, const gpu::PipelineSet& pipelines,
                         wgpu::CommandEncoder& encoder, uint32_t view, const gpu::Target& colour,
                         const wgpu::TextureView& depth);

}  // namespace ge::brush::app
