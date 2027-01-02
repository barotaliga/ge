// See fallen_draw.hpp.
//
// ge:summary Writes each fallen body's skin and stumps into the morph pass's pool models
// ge:keywords ragdoll fallen pool stump gib flesh write_fallen morph buffers
// ge:skill render shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/client/figures/fallen_draw.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/output.hpp"
#include "detail/vec.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace rg = ge::ragdoll;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::mul;

namespace {

constexpr size_t kVertexBytes = 16, kUvBytes = 8, kIndexBytes = 4;  // render/morph.hpp's layout

gr::MorphModel empty_model(uint32_t verts, uint32_t indices, uint32_t frames) {
  gr::MorphModel m;
  m.uv.assign(size_t(verts) * 2, 0.0f);
  m.indices.assign(indices, 0);
  m.positions.assign(frames, std::vector<float>(size_t(verts) * 3, 0.0f));
  m.normals.assign(frames, std::vector<float>(size_t(verts) * 3, 0.0f));
  return m;
}

// `at` (a body's frame, m a unit of its scale) as the pass's vertices about its place.
void pack(std::span<const Vec3> at, std::span<const Vec3> normal, double scale,
          std::vector<uint32_t>& packed, std::vector<float>& cpu) {
  packed.resize(at.size() * 4);
  cpu.resize(at.size() * 3);
  for (size_t v = 0; v < at.size(); v++) {
    const Vec3 p = mul(mirrored(at[v]), scale), n = mirrored(normal[v]);
    const float pf[3] = {float(p.x), float(p.y), float(p.z)};
    const float nf[3] = {float(n.x), float(n.y), float(n.z)};
    gr::pack_morph_vertex(pf, nf, &packed[v * 4]);
    std::copy_n(pf, 3, &cpu[v * 3]);
  }
}

// What a write goes to: the pass's buffers (none in a test) and the CPU's shape.
struct Out {
  ge::gpu::Device* device;
  gr::Morph* morph;
  uint32_t model;                       // in the pass
  uint64_t vertex_at, index_at, uv_at;  // where it starts there
  uint32_t room;                        // its vertices a frame
  gr::MorphModel* shape;

  void frame(uint32_t f, const std::vector<uint32_t>& packed) const {
    if (device == nullptr || !morph->vertices || packed.empty()) return;
    device->queue.WriteBuffer(morph->vertices, (vertex_at + uint64_t(room) * f) * kVertexBytes,
                              packed.data(), packed.size() * sizeof(uint32_t));
  }
  void corners(const std::vector<float>& uv) const {
    if (device == nullptr || !morph->uvs || uv.empty()) return;
    device->queue.WriteBuffer(morph->uvs, uv_at * kUvBytes, uv.data(), uv.size() * sizeof(float));
  }
  void triangles(std::span<const uint32_t> tris) const {
    shape->indices.assign(tris.begin(), tris.end());
    if (morph == nullptr) return;
    if (model < morph->index_counts.size()) morph->index_counts[model] = uint32_t(tris.size());
    if (device != nullptr && morph->indices && !tris.empty())
      device->queue.WriteBuffer(morph->indices, index_at * kIndexBytes, tris.data(),
                                tris.size() * sizeof(uint32_t));
  }
  // The ball its shadow on itself is fitted round (render/morph.hpp's bounds).
  void bound(const std::vector<float>& at) const {
    if (morph == nullptr || size_t(model) * 4 + 3 >= morph->bounds.size() || at.empty()) return;
    float lo[3] = {at[0], at[1], at[2]}, hi[3] = {at[0], at[1], at[2]};
    for (size_t i = 0; i < at.size(); i += 3)
      for (size_t k = 0; k < 3; k++) {
        lo[k] = std::min(lo[k], at[i + k]);
        hi[k] = std::max(hi[k], at[i + k]);
      }
    float r2 = 0;
    for (size_t k = 0; k < 3; k++) {
      morph->bounds[size_t(model) * 4 + k] = 0.5f * (lo[k] + hi[k]);
      r2 += 0.25f * (hi[k] - lo[k]) * (hi[k] - lo[k]);
    }
    morph->bounds[size_t(model) * 4 + 3] = std::sqrt(r2) * 1.01f + 1e-3f;
  }
};

Out out_of(ge::gpu::Device* device, gr::Morph* morph, std::vector<gr::MorphModel>& shapes,
           const FallenPool& pool, int32_t place, bool stump) {
  const uint32_t model = stump ? pool.stump(place) : pool.skin(place);
  const size_t k = model - pool.first;
  return {device,
          morph,
          model,
          pool.vertex_at[k],
          pool.index_at[k],
          pool.uv_at[k],
          stump ? kFallenStumpVerts : pool.verts,
          &shapes[model]};
}

// The rest frame and the coordinates of the skin `b` wears, the cut's vertices between their
// triangle's corners.
void write_rest(const Out& out, FallenPool& pool, const Fallen& b, const gr::MorphModel& rest) {
  const rg::Carving& g = b.makeup->carving;
  const size_t n = g.verts, all = n + g.cut.size();
  pool.pose.at.resize(all);
  pool.uv.assign(all * 2, 0.0f);
  const std::vector<float>& at = rest.positions[0];
  for (size_t v = 0; v < n; v++)
    pool.pose.at[v] = mirrored({at[v * 3], at[v * 3 + 1], at[v * 3 + 2]});
  if (rest.uv.size() >= n * 2) std::copy_n(rest.uv.begin(), n * 2, pool.uv.begin());
  for (size_t i = 0; i < g.cut.size(); i++) {
    const rg::CutVertex& c = g.cut[i];
    Vec3 p{0, 0, 0};
    for (size_t k = 0; k < 3; k++) {
      p = add(p, mul(pool.pose.at[c.of[k]], double(c.weight[k])));
      for (size_t a = 0; a < 2; a++)
        pool.uv[(n + i) * 2 + a] += pool.uv[size_t(c.of[k]) * 2 + a] * c.weight[k];
    }
    pool.pose.at[n + i] = p;
  }
  pool.pose.normal.assign(all, Vec3{0, 1, 0});
  out.shape->positions.resize(kFallenFrames);
  pack(pool.pose.at, pool.pose.normal, b.scale, pool.packed, out.shape->positions[0]);
  out.shape->uv = pool.uv;
  out.frame(0, pool.packed);
  out.corners(pool.uv);
}

// The triangles as `b` is torn now, and the corners of the stumps laid bare.
void write_triangles(const Out& skin, const Out& stump, FallenPool& pool, const FallenMesh& m,
                     const Fallen& b) {
  skin.triangles(skin_triangles(b, m));
  stump_corners(b, m, pool.uv);
  stump.corners(pool.uv);
  stump.triangles(m.stump_index);
}

// The pose now into the frame `f` of the skin and of the stumps.
void write_pose(const Out& skin, const Out& stump, FallenPool& pool, const FallenMesh& m,
                const Fallen& b, uint32_t f) {
  FallenPose& pose = pool.pose;
  carry_fallen(b, m, pose);
  pack(std::span<const Vec3>(pose.at).first(pose.normal.size()), pose.normal, b.scale, pool.packed,
       skin.shape->positions[f]);
  skin.frame(f, pool.packed);
  skin.bound(skin.shape->positions[f]);

  stump.shape->positions.resize(2);
  std::vector<float>& cpu = stump.shape->positions[f - 1];
  pack(pose.inner, pose.inner_normal, b.scale, pool.packed, cpu);
  if (cpu.empty()) return;
  stump.frame(f - 1, pool.packed);
  stump.bound(cpu);
}

}  // namespace

void list_fallen_flesh(std::vector<gr::MorphModel>& morphs, FallenPool& pool) {
  pool.flesh = uint32_t(morphs.size());
  gr::MorphSkin& skin = morphs.emplace_back().skin;
  skin.width = skin.height = uint32_t(rg::kFleshSize);
  skin.rgba = rg::flesh_texture();
}

void list_fallen_pool(std::vector<gr::MorphModel>& morphs, uint32_t most_verts,
                      uint32_t most_indices, FallenPool& pool) {
  if (pool.flesh == FallenPool::kNone) list_fallen_flesh(morphs, pool);
  pool.verts = most_verts + std::max(kFallenCutVerts, most_verts / 4 * 3);
  pool.indices = most_indices + std::max(kFallenCutIndices, most_indices);
  pool.first = uint32_t(morphs.size());
  morphs.insert(morphs.end(), size_t(kFallenPlaces),
                empty_model(pool.verts, pool.indices, kFallenFrames));
  morphs.insert(morphs.end(), size_t(kFallenPlaces),
                empty_model(kFallenStumpVerts, kFallenStumpIndices, 2));
}

void place_fallen_pool(std::span<const gr::MorphModel> morphs, FallenPool& pool) {
  pool.vertex_at.clear();
  pool.index_at.clear();
  pool.uv_at.clear();
  if (!pool.there()) return;
  uint64_t vertex = 0, index = 0, uv = 0;
  for (size_t m = 0; m < morphs.size(); m++) {
    if (m >= pool.first && m < size_t(pool.first) + size_t(kFallenPlaces) * 2) {
      pool.vertex_at.push_back(vertex);
      pool.index_at.push_back(index);
      pool.uv_at.push_back(uv);
    }
    vertex += uint64_t(morphs[m].vertex_count()) * morphs[m].positions.size();
    index += morphs[m].indices.size();
    uv += morphs[m].vertex_count();
  }
  pool.mesh.assign(size_t(kFallenPlaces), FallenMesh{});
}

bool fallen_fits(const FallenPool& pool, const Makeup& made) {
  const rg::Carving& g = made.carving;
  return pool.there() && g.verts + g.cut.size() <= pool.verts &&
         g.tris.size() + g.split_index.size() <= pool.indices;
}

bool fallen_has_room(FallenPool& pool, const std::shared_ptr<const Makeup>& made) {
  if (made == nullptr) return false;
  if (fallen_fits(pool, *made)) return true;
  if (!pool.there() || std::ranges::find(pool.refused, made) != pool.refused.end()) return false;
  pool.refused.push_back(made);
  const rg::Carving& g = made->carving;
  ge::core::output::warn("shooters_edge: a dead figure stays standing: its body needs " +
                         std::to_string(g.verts + g.cut.size()) + " vertices and " +
                         std::to_string(g.tris.size() + g.split_index.size()) +
                         " indices, and there is room for " + std::to_string(pool.verts) + " and " +
                         std::to_string(pool.indices) +
                         "; next: raise kFallenCutVerts or kFallenCutIndices in "
                         "client/figures/fallen_draw.hpp");
  return false;
}

void write_fallen(ge::gpu::Device* device, gr::Morph* morph, std::vector<gr::MorphModel>& shapes,
                  FallenPool& pool, const Fallen& b, int32_t place, const gr::MorphModel& rest) {
  if (!pool.there() || !b.used || size_t(place) >= pool.mesh.size()) return;
  FallenMesh& m = pool.mesh[size_t(place)];
  const Out skin = out_of(device, morph, shapes, pool, place, false);
  const Out stump = out_of(device, morph, shapes, pool, place, true);
  const bool born = m.body != b.serial;
  if (born) {
    m = FallenMesh{};
    m.now.frame_a = m.now.frame_b = 2;
    write_rest(skin, pool, b, rest);
  }
  if (cut_fallen(b, m)) {
    write_triangles(skin, stump, pool, m, b);
    m.written = 0;
  }
  if (m.moved != b.moved) m.written = 0;
  m.moved = b.moved;
  m.last = m.now;
  if (m.written < 2) {
    m.written++;
    const uint32_t f = m.now.frame_a == 1 ? 2 : 1;
    write_pose(skin, stump, pool, m, b, f);
    m.now.frame_a = m.now.frame_b = f;
  }
  for (int k = 0; k < 3; k++) m.now.position[k] = b.place[k];
  if (born) {
    m.last = m.now;
    skin.shape->positions[2] = skin.shape->positions[1];  // nothing before it yet
  }
}

}  // namespace shooters_edge::client
