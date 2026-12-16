// The models played on the GPU (material_morph.hpp), on the draw's side: the store sent to the
// GPU when it has grown, and a mesh's blend and light as its draws' records hold them.
//
// ge:summary The morph store sent to the GPU, a mesh's blend and light for its stage records
// ge:keywords morph gpu-blend send-morphs stage-morph entity-light material-draw
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#pragma once

#include <cstddef>

#include "brush/app/grid_light.hpp"
#include "brush/app/material_morph.hpp"
#include "gpu/device.hpp"

namespace ge::brush::app {

StageMorph stage_morph(const MorphStore& store, const MeshMorph& morph, const EntityLight& light);

// The store on the GPU: what of it was sent, sent again whole when it has grown.
struct MorphDraw {
  wgpu::Buffer vertices, indices, frames;
  size_t sent_vertices = 0, sent_indices = 0, sent_frames = 0, sent_surfaces = 0;
};

// Sends the store when it has grown since it was last sent (the first time too, an empty store
// as one place-holding vertex); true when the buffers are new, so the groups that read them are
// made again.
bool send_morphs(gpu::Device& device, const MorphStore& store, MorphDraw& draw);

}  // namespace ge::brush::app
