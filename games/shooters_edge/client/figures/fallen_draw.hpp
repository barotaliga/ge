// THE FALLEN AS DRAWN by the vertex-animated models' pass (render/morph.hpp): a body's mesh is
// carried by its bones into models of its own, one a place (fallen.hpp's kFallenPlaces), rather
// than into its own model's frames, since a body that tears has vertices its model has not.
//
// - THE POOL is made with the map's models: for each place a SKIN model, whose picture is the one
//   the figure wore, and a STUMP model for what is inside it where it came apart, all of them in
//   one flesh picture. Their frames, corners and triangles are written as bodies fall and tear.
// - THE FRAMES of a skin model: 0 is the figure's own rest frame, so blood soaked into it while it
//   lived stays where it was (MorphBlood's places are the rest frame's), 1 and 2 take turns holding
//   the pose now and the one before (its motion). A body that lies still is not written again.
// - THE CPU'S COPY (`shapes`) holds the same, cut to what is used, for what reads a figure's
//   triangles: shadows, wounds, liquids, the living light.
//
// ge:summary The fallen bodies' meshes: carried, torn and capped into the morph pass's pool models
// ge:keywords ragdoll fallen pool stump gib flesh write_fallen draw_fallen list_fallen_pool
// ge:keywords fallen-pool fallen-mesh index_counts
// ge:skill render shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "render/morph.hpp"
#include "shooters_edge/client/figures/fallen_shape.hpp"

namespace shooters_edge::client {

inline constexpr uint32_t kFallenFrames = 3;  // a skin model's: its rest, and two that take turns
// The least room for what a carving adds to a skin; a finer model's grows with it. A body of 800 to
// 2000 vertices gains 2000 to 3100.
inline constexpr uint32_t kFallenCutVerts = 4096;
inline constexpr uint32_t kFallenCutIndices = 24000;

// One place's mesh.
struct FallenMesh : FallenShape {
  uint32_t moved = 0;  // Fallen::moved as last written
  int written = 0;     // the frames since that hold it: 2, both do
  ge::render::MorphPose now, last;
};

struct FallenPool {
  static constexpr uint32_t kNone = ~0u;
  uint32_t first = kNone;  // the skins' first morph model, the stumps' kFallenPlaces after it
  uint32_t flesh = kNone;  // the skin-only model the stumps wear
  uint32_t verts = 0, indices = 0;  // room in each skin model
  // Where each of the pool's models starts in the pass's buffers (skins, then stumps).
  std::vector<uint64_t> vertex_at, index_at, uv_at;
  std::vector<FallenMesh> mesh;                        // a place each
  std::vector<std::shared_ptr<const Makeup>> refused;  // the bodies said to have no room
  // Scratch.
  FallenPose pose;
  std::vector<uint32_t> packed;
  std::vector<float> uv;

  bool there() const { return first != kNone; }
  uint32_t skin(int32_t place) const { return first + uint32_t(place); }
  uint32_t stump(int32_t place) const { return first + uint32_t(kFallenPlaces + place); }
};

// The picture of flesh listed among `morphs`: before the pictures the atlas may have no room for.
void list_fallen_flesh(std::vector<ge::render::MorphModel>& morphs, FallenPool& pool);
// The pool's models put after `morphs`, with room for the largest model `most_verts` and
// `most_indices` say falls (the flesh first, when it is not listed yet).
void list_fallen_pool(std::vector<ge::render::MorphModel>& morphs, uint32_t most_verts,
                      uint32_t most_indices, FallenPool& pool);
// Where they start in the buffers of a pass made from `morphs` (render/morph.hpp's
// pack_morph_models: every model's in turn), before their arrays are moved out.
void place_fallen_pool(std::span<const ge::render::MorphModel> morphs, FallenPool& pool);

// Whether a body of `makeup` has room there.
bool fallen_fits(const FallenPool& pool, const Makeup& makeup);
// The same for a body about to fall; one without room stays standing, and the log says so, once.
bool fallen_has_room(FallenPool& pool, const std::shared_ptr<const Makeup>& makeup);

// `b` in place `place` written as it stands now where it changed: `rest` its own model's frame 0
// (that model's shape, with its coordinates). `device` and `morph` null: the CPU's copy alone.
void write_fallen(ge::gpu::Device* device, ge::render::Morph* morph,
                  std::vector<ge::render::MorphModel>& shapes, FallenPool& pool, const Fallen& b,
                  int32_t place, const ge::render::MorphModel& rest);

}  // namespace shooters_edge::client
