// See talking_draw.hpp.
//
// ge:summary Places each told face in the pool, poses it and writes it to the morph pass
// ge:keywords talking-face talk-pool face_models give_face list_talk_pool morph buffers film
// ge:skill render shooter movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#include "shooters_edge/client/figures/talking_draw.hpp"

#include <algorithm>
#include <cmath>

#include "morph/model.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"

namespace shooters_edge::client {

using namespace detail::world_models;

namespace {

constexpr uint32_t kTalkFrames = 3;
constexpr size_t kVertexBytes = 16, kUvBytes = 8, kIndexBytes = 4;  // render/morph.hpp's layout

// The place `p`'s face has, one of its own when it had none.
int32_t place_of(TalkPool& pool, const Placed& p, const ModelKind& k, uint32_t rest) {
  int32_t free = -1;
  for (size_t i = 0; i < pool.mesh.size(); i++) {
    TalkMesh& m = pool.mesh[i];
    if (m.entity == p.entity && m.face == k.face.get() && m.rest == rest) return int32_t(i);
    if (m.picture != pool.picture && (free < 0 || m.picture < pool.mesh[size_t(free)].picture))
      free = int32_t(i);
  }
  if (free >= 0) pool.mesh[size_t(free)] = {p.entity, k.face.get(), rest, 0, 1, 1};
  return free;
}

// Its points as `packed` and as the CPU keeps them.
void pack(std::span<const float> at, std::span<const float> normal, std::vector<uint32_t>& packed) {
  packed.resize(at.size() / 3 * 4);
  for (size_t v = 0; v * 3 < at.size(); v++)
    gr::pack_morph_vertex(&at[v * 3], &normal[v * 3], &packed[v * 4]);
}

void write(ge::gpu::Device* d, WorldModels& m, int32_t place, uint32_t frame) {
  TalkPool& pool = m.talking;
  if (d == nullptr || !m.has_morph || !m.morph.vertices) return;
  d->queue.WriteBuffer(
      m.morph.vertices,
      (pool.vertex_at[size_t(place)] + uint64_t{pool.points} * frame) * kVertexBytes,
      pool.packed.data(), pool.packed.size() * sizeof(uint32_t));
}

// What does not change while it speaks: its triangles, its coordinates and its own first frame.
void begin(ge::gpu::Device* d, WorldModels& m, int32_t place) {
  TalkPool& pool = m.talking;
  const TalkMesh& mesh = pool.mesh[size_t(place)];
  const FaceMesh& f = *mesh.face;
  const uint32_t model = pool.first + uint32_t(place);
  gr::MorphModel& shape = m.shapes[model];
  shape.indices = f.tris;
  shape.uv = f.uv;
  shape.positions.resize(kTalkFrames);
  pose_face(f, m.shapes[mesh.rest].positions[0], f.normals[0], {}, shape.positions[0],
            pool.out_normal);
  pack(shape.positions[0], pool.out_normal, pool.packed);
  write(d, m, place, 0);
  if (model < m.morph.index_counts.size()) m.morph.index_counts[model] = uint32_t(f.tris.size());
  if (size_t(model) * 4 + 3 < m.morph.bounds.size())
    std::copy_n(&m.morph.bounds[size_t{mesh.rest} * 4], 4, &m.morph.bounds[size_t(model) * 4]);
  if (d == nullptr || !m.has_morph || !m.morph.indices) return;
  d->queue.WriteBuffer(m.morph.indices, pool.index_at[size_t(place)] * kIndexBytes, f.tris.data(),
                       f.tris.size() * sizeof(uint32_t));
  d->queue.WriteBuffer(m.morph.uvs, pool.uv_at[size_t(place)] * kUvBytes, f.uv.data(),
                       f.uv.size() * sizeof(float));
}

}  // namespace

void give_face(ModelKind& k, const gr::MorphModel& mesh, const ge::morph::Model& model,
               std::string_view path) {
  const FaceMarks* marks = nullptr;
  for (const ClientModule* cm : client_modules())
    if (marks == nullptr && cm->face_marks != nullptr) marks = cm->face_marks(path);
  if (marks == nullptr || mesh.positions.size() < model.frames.size()) return;
  std::vector<std::string> names;
  names.reserve(model.frames.size());
  for (const ge::morph::Frame& f : model.frames) names.push_back(f.name);
  k.face = make_face(mesh, names, *marks);
}

void list_talk_pool(std::vector<gr::MorphModel>& morphs,
                    std::span<const std::vector<ModelKind>* const> kinds, TalkPool& pool) {
  for (const std::vector<ModelKind>* const list : kinds)
    for (const ModelKind& k : *list)
      if (k.face != nullptr) {
        pool.points = std::max(pool.points, uint32_t(k.face->points.size()));
        pool.indices = std::max(pool.indices, uint32_t(k.face->tris.size()));
      }
  if (pool.points == 0) return;
  pool.first = uint32_t(morphs.size());
  gr::MorphModel room;
  room.uv.assign(size_t{pool.points} * 2, 0.0f);
  room.indices.assign(pool.indices, 0);
  room.positions.assign(kTalkFrames, std::vector<float>(size_t{pool.points} * 3, 0.0f));
  room.normals = room.positions;
  morphs.insert(morphs.end(), size_t(kTalkingPlaces), room);
}

void place_talk_pool(std::span<const gr::MorphModel> morphs, TalkPool& pool) {
  pool.vertex_at.clear();
  pool.index_at.clear();
  pool.uv_at.clear();
  if (!pool.there()) return;
  uint64_t vertex = 0, index = 0, uv = 0;
  for (size_t m = 0; m < morphs.size(); m++) {
    if (m >= pool.first && m < size_t{pool.first} + size_t(kTalkingPlaces)) {
      pool.vertex_at.push_back(vertex);
      pool.index_at.push_back(index);
      pool.uv_at.push_back(uv);
    }
    vertex += uint64_t{morphs[m].vertex_count()} * morphs[m].positions.size();
    index += morphs[m].indices.size();
    uv += morphs[m].vertex_count();
  }
  pool.mesh.assign(size_t(kTalkingPlaces), TalkMesh{});
}

std::span<const Placed> face_models(ge::gpu::Device* d, WorldModels& m,
                                    std::span<const Placed> placed, double t,
                                    std::vector<Placed>& kept) {
  TalkPool& pool = m.talking;
  const auto speaks = [&](const Placed& p) {
    return p.face.told && p.fallen < 0 && p.entity > 0 && p.modelindex > 0 &&
           size_t(p.modelindex) < m.kinds.size();
  };
  if (!pool.there() || !std::ranges::any_of(placed, speaks)) return placed;
  pool.picture++;
  kept.assign(placed.begin(), placed.end());
  for (Placed& p : kept) {
    if (!speaks(p)) continue;
    Worn worn;
    const ModelKind& k = drawn_kind(m, p, &worn);
    if (k.face == nullptr || k.is != ModelKind::Is::alias) continue;
    const double at = k.synced ? t : t + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
    const uint32_t rest = k.first + models::frame_in(k.skins, p.skin, at);
    if (rest >= m.shapes.size()) continue;
    uint32_t a = 0, b = 0;
    float f = 0;
    frames_of(k, p, at, a, b, f);
    const std::vector<std::vector<float>>& frames = m.shapes[rest].positions;
    if (a >= frames.size() || b >= frames.size() || b >= k.face->normals.size() ||
        a >= k.face->normals.size())
      continue;
    const int32_t place = place_of(pool, p, k, rest);
    if (place < 0) break;
    TalkMesh& mesh = pool.mesh[size_t(place)];
    const bool fresh = mesh.picture == 0;
    if (fresh) begin(d, m, place);
    const auto between = [&](const std::vector<float>& from, const std::vector<float>& to,
                             std::vector<float>& out) {
      out.resize(from.size());
      for (size_t i = 0; i < from.size(); i++) out[i] = from[i] + (to[i] - from[i]) * f;
    };
    between(frames[a], frames[b], pool.at);
    between(k.face->normals[a], k.face->normals[b], pool.normal);
    const bool went_on = !fresh && mesh.picture + 1 == pool.picture;
    mesh.last = mesh.now;
    mesh.now = mesh.now == 1 ? 2 : 1;
    if (!went_on) mesh.last = mesh.now;
    mesh.picture = pool.picture;
    std::vector<float>& shape = m.shapes[pool.first + uint32_t(place)].positions[mesh.now];
    pose_face(*k.face, pool.at, pool.normal, p.face, shape, pool.out_normal);
    pack(shape, pool.out_normal, pool.packed);
    write(d, m, place, mesh.now);
    p.talks = place;
  }
  return kept;
}

}  // namespace shooters_edge::client
