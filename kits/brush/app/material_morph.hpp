// A MODEL PLAYED ON THE GPU (material_draw.hpp's meshes): a vertex-animated model's surface kept
// in the scene once, every frame's places and directions with it, so a frame that draws it hands
// over only which two frames it stands between, how far, and the light on it. The vertex stage
// blends the two frames, as the CPU blend does (morph/blend.hpp: the places by the share of the
// older frame, the directions the same, their length set by the quick inverse root), and lights
// it by the grid's light (grid_light.hpp's `lit_colour`): the colour bytes the classic picture
// gives each vertex, one shade off at most where the GPU rounds otherwise.
//
//   const int32_t id = add_morph(scene, st, indices, places, directions, frames);
//   mesh.morph = {id, before, frame, back};  mesh.light = entity_light(...);
//
// ge:summary A vertex-animated model's surface kept once on the GPU, blended and lit there
// ge:keywords morph gpu-blend vertex-animation md3 frames backlerp entity-light lit_colour
// ge:keywords quick_inverse_root material-draw mesh
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::brush::app {

// One surface: its vertices and indices (local to it) in the store's lists, its frames' rows
// (six floats a vertex: place, then direction) from `first_frame` vertices on.
struct SceneMorph {
  uint32_t first_vertex = 0, vertex_count = 0;
  uint32_t first_index = 0, index_count = 0;
  uint32_t first_frame = 0, frames = 0;
};

struct MorphStore {
  std::vector<SceneMorph> surfaces;
  std::vector<float> st;  // two a vertex
  std::vector<uint32_t> indices;
  std::vector<float> frames;      // place xyz, direction xyz, a vertex a frame
  std::vector<const void*> keys;  // in step with `surfaces`: what the caller named each by
};

// What a mesh asks of its surface this frame: `back` of frame `before` showing over `frame`.
struct MeshMorph {
  int32_t surface = -1;  // add_morph's answer; -1 the mesh's own vertices
  int32_t before = 0, frame = 0;
  float back = 0;
};

// A surface of `vertex_count` vertices: `st` two a vertex, `indices` into its own vertices,
// `places` and `directions` three a vertex a frame, named by `key` (the caller's own surface, so
// a model drawn in several skins is kept once). Its row in `store.surfaces`, -1 when refused.
int32_t add_morph(MorphStore& store, const void* key, std::span<const float> st,
                  std::span<const uint32_t> indices, std::span<const float> places,
                  std::span<const float> directions, uint32_t vertex_count, uint32_t frames);
// The row added under `key`, -1 none.
int32_t morph_of(const MorphStore& store, const void* key);

// A draw's record of its mesh's blend and light (StageRecord::morph; the same bytes in
// material.wgsl). `offsets`: x and y, a frame's row less the surface's first vertex, so the vertex
// number the draw sees (its index plus the surface's first vertex) added to it is that vertex's
// row; z the share of the older frame (its bits); w how: 0 the mesh's own vertices, 1 frame y
// alone (its directions as stored), 2 the two blended.
struct StageMorph {
  float toward[4] = {};  // w: its figure in the living light, one past it; 0 none
  float ambient[4] = {};
  float directed[4] = {};
  float ambient_bytes[4] = {};
  uint32_t offsets[4] = {};
};
static_assert(sizeof(StageMorph) == 80);

}  // namespace ge::brush::app
