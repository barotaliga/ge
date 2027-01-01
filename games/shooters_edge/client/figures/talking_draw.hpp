// THE FACES THAT SPEAK AS DRAWN by the vertex-animated models' pass (render/morph.hpp): a figure a
// film has told a face (told_face.hpp) is drawn from a model of its own, one a place, made from its
// own model's pose each picture (talking_face.hpp) and worn in the same skin. Frame 0 of such a
// model is the figure's own first, 1 and 2 take turns holding the pose now and the one before (its
// motion), as the fallen's are (fallen_draw.hpp); the CPU's copy is kept beside them for what reads
// a figure's triangles.
//
// ge:summary Each speaking figure's face mesh posed into a spare model of the morph pass
// ge:keywords talking-face talk-pool write_face list_talk_pool face_models mouth film morph
// ge:skill render shooter movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "render/morph.hpp"
#include "shooters_edge/client/figures/talking_face.hpp"

namespace ge::morph {
struct Model;
}

namespace shooters_edge::client {

struct ModelKind;
struct Placed;
struct WorldModels;

// Whose face is in a place, and the frames that hold it now and in the picture before.
struct TalkMesh {
  int entity = 0;  // 0: nobody's
  const FaceMesh* face = nullptr;
  uint32_t rest = 0;  // the model whose skin it wears
  uint64_t picture = 0;
  uint32_t now = 1, last = 1;
};

struct TalkPool {
  static constexpr uint32_t kNone = ~0u;
  uint32_t first = kNone;  // kTalkingPlaces models
  uint32_t points = 0, indices = 0;
  std::vector<uint64_t> vertex_at, index_at, uv_at;
  std::vector<TalkMesh> mesh;
  uint64_t picture = 0;
  std::vector<float> at, normal, out, out_normal;
  std::vector<uint32_t> packed;
  bool there() const { return first != kNone; }
};

// `k`'s face by its game's marks for the model file `path`, when it has any.
void give_face(ModelKind& k, const ge::render::MorphModel& mesh, const ge::morph::Model& model,
               std::string_view path);

// The pool's models put after `morphs`, with room for the largest face among `kinds`.
void list_talk_pool(std::vector<ge::render::MorphModel>& morphs,
                    std::span<const std::vector<ModelKind>* const> kinds, TalkPool& pool);
// Where they start in the pass's buffers.
void place_talk_pool(std::span<const ge::render::MorphModel> morphs, TalkPool& pool);

// `placed` with everyone told a face given a place in the pool (`Placed::talks`) and posed there as
// they stand at `t`, into `kept`; the same list when nobody is. `device` null: the CPU's copy
// alone.
std::span<const Placed> face_models(ge::gpu::Device* device, WorldModels& m,
                                    std::span<const Placed> placed, double t,
                                    std::vector<Placed>& kept);

}  // namespace shooters_edge::client
