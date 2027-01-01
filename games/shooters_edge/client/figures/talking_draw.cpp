// See talking_draw.hpp.
//
// ge:summary Places each told face in the pool, poses it and writes it to the morph pass
// ge:keywords talking-face talk-pool face_models moved-face ride_hand limbs give_face
// ge:keywords list_talk_pool morph buffers film
// ge:skill render shooter movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#include "shooters_edge/client/figures/talking_draw.hpp"

#include <algorithm>
#include <cmath>

#include "bsp/map.hpp"
#include "core/output.hpp"
#include "morph/model.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"

namespace shooters_edge::client {

using namespace detail::world_models;

namespace {

constexpr uint32_t kTalkFrames = 3;
constexpr size_t kVertexBytes = 16, kUvBytes = 8, kIndexBytes = 4;  // render/morph.hpp's layout

// The most a face is cut into beside the model's own points (its indices: three times two each).
constexpr uint32_t kFineCorners = 12000;

// What one figure is given in this picture: its mouth cut by a game's measures, its painted face
// that bends, or neither (its limbs alone), on the skeleton its bends turn.
struct Wears {
  const FaceMesh* face = nullptr;
  const ge::face::Face* front = nullptr;
  std::shared_ptr<const Makeup> bones;
  uint32_t rest = 0;
  bool any() const { return face != nullptr || front != nullptr || bones != nullptr; }
};

// The place `entity`'s figure has, one of its own when it had none.
int32_t place_of(TalkPool& pool, int entity, const Wears& w) {
  int32_t free = -1;
  for (size_t i = 0; i < pool.mesh.size(); i++) {
    TalkMesh& m = pool.mesh[i];
    if (m.entity == entity && m.face == w.face && m.front == w.front && m.rest == w.rest)
      return int32_t(i);
    if (m.picture != pool.picture && (free < 0 || m.picture < pool.mesh[size_t(free)].picture))
      free = int32_t(i);
  }
  if (free >= 0) {
    TalkMesh& m = pool.mesh[size_t(free)];
    m = {};
    m.entity = entity, m.face = w.face, m.front = w.front, m.rest = w.rest;
  }
  return free;
}

// `k`'s painted face, cut the first time it is asked for.
const ge::face::Face* front_of(WorldModels& m, const ModelKind& k) {
  TalkPool& pool = m.talking;
  if (k.front == nullptr || !pool.insides) return nullptr;
  const auto [at, fresh] = pool.cut.try_emplace(k.first);
  if (fresh) {
    const gr::MorphModel& mesh = m.shapes[k.first];
    // Metres: x ahead, y up, z to its left.
    constexpr ge::face::Stance kStands{{0, 0, 1}, {0, 1, 0}, {1, 0, 0}};
    at->second = cut_face(*k.front, {mesh.positions[size_t(k.front->frame)], mesh.uv, mesh.indices},
                          kStands, ge::bsp::kUnitM);
    if (at->second != nullptr && (at->second->rest.at.size() > pool.points ||
                                  at->second->rest.indices.size() > pool.indices)) {
      ge::core::output::status("shooters_edge: " + std::string(k.front->model) +
                               "'s face is cut too fine for its room (next: raise kFineCorners in "
                               "client/figures/talking_draw.cpp)");
      at->second = nullptr;
    }
  }
  return at->second.get();
}

// Its points as `packed` and as the CPU keeps them.
void pack(std::span<const float> at, std::span<const float> normal, std::vector<uint32_t>& packed) {
  packed.resize(at.size() / 3 * 4);
  for (size_t v = 0; v * 3 < at.size(); v++)
    gr::pack_morph_vertex(&at[v * 3], &normal[v * 3], &packed[v * 4]);
}

// `place` counts on into the insides.
void write(ge::gpu::Device* d, WorldModels& m, size_t place, uint32_t frame) {
  TalkPool& pool = m.talking;
  if (d == nullptr || !m.has_morph || !m.morph.vertices) return;
  const uint64_t points =
      place < size_t(kTalkingPlaces) ? pool.points : inside_mesh().uv.size() / 2;
  d->queue.WriteBuffer(m.morph.vertices, (pool.vertex_at[place] + points * frame) * kVertexBytes,
                       pool.packed.data(), pool.packed.size() * sizeof(uint32_t));
}

// What does not change while it moves: its triangles, its coordinates and its own first frame.
void begin(ge::gpu::Device* d, WorldModels& m, int32_t place) {
  TalkPool& pool = m.talking;
  TalkMesh& mesh = pool.mesh[size_t(place)];
  const uint32_t model = pool.first + uint32_t(place);
  const gr::MorphModel& own = m.shapes[mesh.rest];
  gr::MorphModel& shape = m.shapes[model];
  shape.positions.resize(kTalkFrames);
  if (mesh.front != nullptr)
    shape.indices = mesh.front->rest.indices, shape.uv = mesh.front->rest.uv;
  else if (mesh.face != nullptr)
    shape.indices = mesh.face->tris, shape.uv = mesh.face->uv;
  else
    shape.indices = own.indices, shape.uv = own.uv;
  if (mesh.front == nullptr && mesh.face != nullptr) {
    pose_face(*mesh.face, own.positions[0], mesh.face->normals[0], {}, shape.positions[0],
              pool.out_normal);
    pack(shape.positions[0], pool.out_normal, pool.packed);
    write(d, m, size_t(place), 0);
  }
  if (model < m.morph.index_counts.size())
    m.morph.index_counts[model] = uint32_t(shape.indices.size());
  for (const uint32_t to : {model, pool.insides ? pool.inside(place) : model})
    if (size_t(to) * 4 + 3 < m.morph.bounds.size())
      std::copy_n(&m.morph.bounds[size_t{mesh.rest} * 4], 4, &m.morph.bounds[size_t(to) * 4]);
  if (d == nullptr || !m.has_morph || !m.morph.indices) return;
  d->queue.WriteBuffer(m.morph.indices, pool.index_at[size_t(place)] * kIndexBytes,
                       shape.indices.data(), shape.indices.size() * sizeof(uint32_t));
  d->queue.WriteBuffer(m.morph.uvs, pool.uv_at[size_t(place)] * kUvBytes, shape.uv.data(),
                       shape.uv.size() * sizeof(float));
}

// The limbs the film bends, and the head of a figure whose mouth no game measured turned to whoever
// it looks at.
std::vector<ge::ragdoll::Bent> bends_of(const ToldFace& told, bool head) {
  constexpr double kRad = 3.14159265358979323846 / 180;
  std::vector<ge::ragdoll::Bent> bends;
  if (told.moved != nullptr) bends = told.moved->limbs;
  if (head && (told.looks || told.nod != 0))
    bends.push_back({.part = ge::ragdoll::PartKind::head,
                     .flex = double(told.nod - told.pitch) * kRad,
                     .twist = double(told.yaw) * kRad});
  return bends;
}

// The model's points in `pool.at` with its limbs bent.
bool bend(TalkPool& pool, const Makeup& bones, std::span<const ge::ragdoll::Bent> limbs,
          bool arms_hang, HandWay& hand) {
  std::vector<ge::core::Vec3> at(pool.at.size() / 3), none;
  for (size_t v = 0; v < at.size(); v++)
    at[v] = mirrored({pool.at[v * 3], pool.at[v * 3 + 1], pool.at[v * 3 + 2]});
  std::vector<ge::ragdoll::Bent> hung;
  if (arms_hang) hung = with_arms_hung(bones, limbs, at), limbs = hung;
  if (!bend_limbs(bones, limbs, at, none, -1, &hand)) return false;
  for (size_t v = 0; v < at.size(); v++) {
    const ge::core::Vec3 p = mirrored(at[v]);
    pool.at[v * 3] = float(p.x), pool.at[v * 3 + 1] = float(p.y), pool.at[v * 3 + 2] = float(p.z);
  }
  return true;
}

}  // namespace

void ride_hand(const TalkPool& pool, const Placed& p, gr::MorphPose& pose) {
  const TalkMesh& mesh = pool.mesh[size_t(p.rides)];
  if (!mesh.hand_moved) return;
  const ge::core::Quat own{pose.rotation[0], pose.rotation[1], pose.rotation[2], pose.rotation[3]};
  const ge::core::Vec3 off = ge::core::rotate(own, mirrored(mesh.hand.at({0, 0, 0})));
  pose.position[0] += off.x * pose.scale;
  pose.position[1] += off.y * pose.scale;
  pose.position[2] += off.z * pose.scale;
  const ge::core::Quat& q = mesh.hand.turn;  // of the body's mirrored frame
  const ge::core::Quat all = ge::core::multiply(own, {-q.x, -q.y, q.z, q.w});
  pose.rotation[0] = float(all.x), pose.rotation[1] = float(all.y);
  pose.rotation[2] = float(all.z), pose.rotation[3] = float(all.w);
}

void give_face(ModelKind& k, const gr::MorphModel& mesh, const ge::morph::Model& model,
               std::string_view path) {
  const FaceMarks* marks = nullptr;
  for (const ClientModule* cm : client_modules()) {
    if (marks == nullptr && cm->face_marks != nullptr) marks = cm->face_marks(path);
    if (k.front == nullptr && cm->front_face != nullptr) k.front = cm->front_face(path);
  }
  if (mesh.positions.size() < model.frames.size()) return;
  if (k.front != nullptr && size_t(k.front->frame) >= model.frames.size()) k.front = nullptr;
  if (k.front != nullptr || k.makeup.valid()) k.seams = model.source_vertex;
  if (marks == nullptr) return;
  std::vector<std::string> names;
  names.reserve(model.frames.size());
  for (const ge::morph::Frame& f : model.frames) names.push_back(f.name);
  k.face = make_face(mesh, names, *marks);
}

void list_talk_pool(std::vector<gr::MorphModel>& morphs,
                    std::span<const std::vector<ModelKind>* const> kinds, TalkPool& pool) {
  const auto room = [&pool](size_t points, size_t indices) {
    pool.points = std::max(pool.points, uint32_t(points));
    pool.indices = std::max(pool.indices, uint32_t(indices));
  };
  for (const std::vector<ModelKind>* const list : kinds)
    for (const ModelKind& k : *list) {
      if (k.face != nullptr) room(k.face->points.size(), k.face->tris.size());
      if (k.seams.empty()) continue;
      const gr::MorphModel& own = morphs[k.first];
      const uint32_t fine = k.front != nullptr ? kFineCorners : 0;
      room(own.vertex_count() + fine, own.indices.size() + size_t{fine} * 6);
      pool.insides = pool.insides || k.front != nullptr;
    }
  if (pool.points == 0) return;
  pool.first = uint32_t(morphs.size());
  gr::MorphModel empty;
  empty.uv.assign(size_t{pool.points} * 2, 0.0f);
  empty.indices.assign(pool.indices, 0);
  empty.positions.assign(kTalkFrames, std::vector<float>(size_t{pool.points} * 3, 0.0f));
  empty.normals = empty.positions;
  morphs.insert(morphs.end(), size_t(kTalkingPlaces), empty);
  if (!pool.insides) return;
  gr::MorphModel inside;
  inside.uv = inside_mesh().uv;
  inside.indices = inside_mesh().tris;
  inside.positions.assign(kTalkFrames, std::vector<float>(inside.uv.size() / 2 * 3, 0.0f));
  inside.normals = inside.positions;
  const ge::assets::Image& picture = inside_picture();
  inside.skin.width = uint32_t(picture.width), inside.skin.height = uint32_t(picture.height);
  inside.skin.rgba = picture.rgba;
  morphs.insert(morphs.end(), size_t(kTalkingPlaces), inside);
}

void place_talk_pool(std::span<const gr::MorphModel> morphs, TalkPool& pool) {
  pool.vertex_at.clear();
  pool.index_at.clear();
  pool.uv_at.clear();
  pool.cut.clear();
  if (!pool.there()) return;
  uint64_t vertex = 0, index = 0, uv = 0;
  for (size_t m = 0; m < morphs.size(); m++) {
    if (m >= pool.first && m < size_t{pool.first} + pool.models()) {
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
    return p.face.told && p.fallen < 0 && p.entity > 0 && p.entity < kCarriedEntity &&
           p.modelindex > 0 && size_t(p.modelindex) < m.kinds.size();
  };
  if (!pool.there() || !std::ranges::any_of(placed, speaks)) return placed;
  pool.picture++;
  kept.assign(placed.begin(), placed.end());
  for (Placed& p : kept) {
    if (!speaks(p)) continue;
    Worn worn;
    const ModelKind& k = drawn_kind(m, p, &worn);
    if (k.is != ModelKind::Is::alias) continue;
    const double at = k.synced ? t : t + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
    Wears w;
    w.rest = k.first + models::frame_in(k.skins, p.skin, at);
    if (w.rest >= m.shapes.size()) continue;
    w.face = k.face.get();
    const bool cut = p.face.moved != nullptr && !ge::face::still(p.face.moved->face);
    if (cut) w.front = front_of(m, k);
    const std::vector<ge::ragdoll::Bent> bends = bends_of(p.face, w.face == nullptr);
    const bool hang = p.face.moved != nullptr && p.face.moved->arms_hang;
    if ((hang || !bends.empty()) && !k.seams.empty() && k.makeup.valid()) w.bones = k.makeup.get();
    if (!w.any()) continue;
    uint32_t a = 0, b = 0;
    float f = 0;
    frames_of(k, p, at, a, b, f);
    const std::vector<std::vector<float>>& frames = m.shapes[w.rest].positions;
    if (a >= frames.size() || b >= frames.size()) continue;
    if (w.face != nullptr && (b >= w.face->normals.size() || a >= w.face->normals.size())) continue;
    const int32_t place = place_of(pool, p.entity, w);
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
    mesh.hand_moved = w.bones != nullptr && bend(pool, *w.bones, bends, hang, mesh.hand);
    if (w.face != nullptr && !mesh.hand_moved) {
      between(w.face->normals[a], w.face->normals[b], pool.normal);
    } else {  // as its frames were shaded when they were read
      ge::morph::Model& body = mesh.body;
      if (body.source_vertex != k.seams) {
        body.source_vertex = k.seams;
        body.indices = m.shapes[w.rest].indices;
        body.st.assign(k.seams.size() * 2, 0.0f);
        body.frames.resize(1);
      }
      if (k.seams.size() * 3 != pool.at.size()) continue;
      body.frames[0].positions = pool.at;
      pool.normal = ge::morph::frame_normals(body, body.frames[0]);
    }
    const bool went_on = !fresh && mesh.picture + 1 == pool.picture;
    mesh.last = mesh.now;
    mesh.now = mesh.now == 1 ? 2 : 1;
    if (!went_on) mesh.last = mesh.now;
    mesh.picture = pool.picture;
    std::vector<float>& shape = m.shapes[pool.first + uint32_t(place)].positions[mesh.now];
    if (w.face != nullptr) {  // its head turned; its mouth too, unless the painted one opens
      ToldFace told = p.face;
      if (w.front != nullptr) told.mouth = 0;
      pose_face(*w.face, pool.at, pool.normal, told, shape, pool.out_normal);
      if (w.front != nullptr) {
        pool.at.assign(shape.begin(), shape.begin() + ptrdiff_t(pool.at.size()));
        pool.normal.assign(pool.out_normal.begin(),
                           pool.out_normal.begin() + ptrdiff_t(pool.at.size()));
      }
    } else {
      shape = pool.at, pool.out_normal = pool.normal;
    }
    mesh.hung = false;
    if (w.front != nullptr) {
      wear_face(mesh.worn, *w.front, p.face.moved->face, pool.at, pool.normal);
      shape = mesh.worn.at, pool.out_normal = mesh.worn.normals;
      mesh.hung = true;
    }
    pack(shape, pool.out_normal, pool.packed);
    write(d, m, size_t(place), mesh.now);
    if (w.front != nullptr) {
      const uint32_t inside = pool.inside(place);
      m.shapes[inside].positions[mesh.now] = mesh.worn.inside_at;
      pack(mesh.worn.inside_at, mesh.worn.inside_normals, pool.packed);
      write(d, m, size_t(kTalkingPlaces) + size_t(place), mesh.now);
      if (inside < m.morph.index_counts.size())
        m.morph.index_counts[inside] = uint32_t(inside_mesh().tris.size());
    }
    p.talks = place;
  }
  for (Placed& p : kept)
    for (size_t i = 0; p.entity > kCarriedEntity && i < pool.mesh.size(); i++)
      if (pool.mesh[i].picture == pool.picture && pool.mesh[i].hand_moved &&
          p.entity == pool.mesh[i].entity + kCarriedEntity)
        p.rides = int(i);
  return kept;
}

}  // namespace shooters_edge::client
