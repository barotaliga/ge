// Models played on the GPU: the store, a mesh's record, the store sent (material_morph.hpp,
// material_morph_draw.hpp).
//
// ge:summary The morph store filled, a mesh's blend and light as a record, the store sent
// ge:keywords morph gpu-blend add-morph send-morphs stage-morph
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include <algorithm>
#include <cstring>

#include "brush/app/material_morph_draw.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {

namespace r = ge::render;

int32_t morph_of(const MorphStore& store, const void* key) {
  const auto at = std::find(store.keys.begin(), store.keys.end(), key);
  return at == store.keys.end() ? -1 : int32_t(at - store.keys.begin());
}

int32_t add_morph(MorphStore& store, const void* key, std::span<const float> st,
                  std::span<const uint32_t> indices, std::span<const float> places,
                  std::span<const float> directions, uint32_t vertex_count, uint32_t frames) {
  const size_t rows = size_t(vertex_count) * frames;
  if (vertex_count == 0 || frames == 0 || st.size() < size_t(vertex_count) * 2 ||
      places.size() < rows * 3 || directions.size() < rows * 3) {
    return -1;
  }
  for (const uint32_t i : indices)
    if (i >= vertex_count) return -1;
  SceneMorph m;
  m.first_vertex = uint32_t(store.st.size() / 2);
  m.vertex_count = vertex_count;
  m.first_index = uint32_t(store.indices.size());
  m.index_count = uint32_t(indices.size());
  m.first_frame = uint32_t(store.frames.size() / 6);
  m.frames = frames;
  store.st.insert(store.st.end(), st.begin(), st.begin() + std::ptrdiff_t(vertex_count) * 2);
  store.indices.insert(store.indices.end(), indices.begin(), indices.end());
  store.frames.reserve(store.frames.size() + rows * 6);
  for (size_t v = 0; v < rows; ++v) {
    store.frames.insert(store.frames.end(), places.begin() + std::ptrdiff_t(v) * 3,
                        places.begin() + std::ptrdiff_t(v) * 3 + 3);
    store.frames.insert(store.frames.end(), directions.begin() + std::ptrdiff_t(v) * 3,
                        directions.begin() + std::ptrdiff_t(v) * 3 + 3);
  }
  store.surfaces.push_back(m);
  store.keys.push_back(key);
  return int32_t(store.surfaces.size() - 1);
}

StageMorph stage_morph(const MorphStore& store, const MeshMorph& morph, const EntityLight& light) {
  StageMorph out;
  if (morph.surface < 0 || size_t(morph.surface) >= store.surfaces.size()) return out;
  const SceneMorph& m = store.surfaces[size_t(morph.surface)];
  int32_t before = morph.before, frame = morph.frame;
  const auto frames = int32_t(m.frames);
  if (before < 0 || before >= frames || frame < 0 || frame >= frames) before = frame = 0;
  const auto row = [&](int32_t f) {
    return uint32_t(int64_t(m.first_frame) + int64_t(f) * m.vertex_count - m.first_vertex);
  };
  out.offsets[0] = row(before);
  out.offsets[1] = row(frame);
  std::memcpy(&out.offsets[2], &morph.back, sizeof(float));
  out.offsets[3] = before == frame || morph.back == 0 ? 1 : 2;
  for (int k = 0; k < 3; ++k) {
    out.toward[k] = light.toward[k];
    out.ambient[k] = light.ambient[k];
    out.directed[k] = light.directed[k];
    out.ambient_bytes[k] = float(light.ambient_bytes[k]);
  }
  return out;
}

bool send_morphs(gpu::Device& device, const MorphStore& store, MorphDraw& draw) {
  const size_t vertices = store.st.size() / 2;
  if (draw.vertices && vertices == draw.sent_vertices &&
      store.indices.size() == draw.sent_indices && store.frames.size() == draw.sent_frames) {
    draw.sent_surfaces = store.surfaces.size();
    return false;
  }
  // The vertices as the draw reads every vertex: the place and direction are the first frame's,
  // read only by what draws them without the blend; the colour white.
  std::vector<SceneVertex> made(std::max<size_t>(vertices, 1));
  for (const SceneMorph& m : store.surfaces) {
    for (uint32_t v = 0; v < m.vertex_count; ++v) {
      SceneVertex& out = made[m.first_vertex + v];
      const float* row = &store.frames[(size_t(m.first_frame) + v) * 6];
      std::copy_n(row, 3, out.pos);
      std::copy_n(row + 3, 3, out.nrm);
      out.st[0] = store.st[(size_t(m.first_vertex) + v) * 2];
      out.st[1] = store.st[(size_t(m.first_vertex) + v) * 2 + 1];
      out.lm[0] = out.lm[1] = 0;
      std::fill_n(out.rgba, 4, uint8_t{255});
    }
  }
  const std::vector<uint32_t> none(3, 0);
  const std::vector<uint32_t>& indices = store.indices.empty() ? none : store.indices;
  const std::vector<float> nothing(6, 0.0f);
  const std::vector<float>& frames = store.frames.empty() ? nothing : store.frames;
  using BU = wgpu::BufferUsage;
  draw.vertices = r::make_buffer(device, "material.morph.vertices",
                                 made.size() * sizeof(SceneVertex), BU::Vertex | BU::CopyDst);
  draw.indices = r::make_buffer(device, "material.morph.indices", indices.size() * sizeof(uint32_t),
                                BU::Index | BU::CopyDst);
  draw.frames = r::make_buffer(device, "material.morph.frames", frames.size() * sizeof(float),
                               BU::Storage | BU::CopyDst);
  device.queue.WriteBuffer(draw.vertices, 0, made.data(), made.size() * sizeof(SceneVertex));
  device.queue.WriteBuffer(draw.indices, 0, indices.data(), indices.size() * sizeof(uint32_t));
  device.queue.WriteBuffer(draw.frames, 0, frames.data(), frames.size() * sizeof(float));
  draw.sent_vertices = vertices;
  draw.sent_indices = store.indices.size();
  draw.sent_frames = store.frames.size();
  draw.sent_surfaces = store.surfaces.size();
  return true;
}

}  // namespace ge::brush::app
