// ge:summary A classic model's cache name and the model without its glowing pieces
// ge:keywords models cache model_name drop_glowing glow fullbright
// ge:skill classic
// ge:test tests/shooters_edge_classicenhance_models_test.cpp
#include "shooters_edge/classic/enhance/models.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "shooters_edge/classic/enhance/palette.hpp"

namespace ge::classic {

std::string model_name(std::string_view path) {
  const size_t slash = path.find('/');
  const size_t from = slash == std::string_view::npos ? 0 : slash + 1;
  const size_t dot = path.rfind('.');
  return std::string(
      path.substr(from, (dot == std::string_view::npos || dot < from ? path.size() : dot) - from));
}

morph::Model drop_glowing(const morph::Model& m) {
  if (m.skins.empty()) return m;
  const morph::Skin& skin = m.skins[0];
  const size_t tris = m.indices.size() / 3;
  // The pieces: triangles joined through a shared file vertex.
  std::vector<int> root(
      m.source_vertex.empty()
          ? 0
          : size_t(*std::max_element(m.source_vertex.begin(), m.source_vertex.end())) + 1);
  for (size_t i = 0; i < root.size(); i++) root[i] = int(i);
  auto find = [&](int x) {
    while (root[size_t(x)] != x) x = root[size_t(x)] = root[size_t(root[size_t(x)])];
    return x;
  };
  for (size_t t = 0; t < tris; t++) {
    const int a = find(m.source_vertex[m.indices[t * 3]]);
    for (size_t k = 1; k < 3; k++) root[size_t(find(m.source_vertex[m.indices[t * 3 + k]]))] = a;
  }
  // A triangle glows when its skin is fullbright at its middle; a piece goes when a quarter of
  // its triangles glow (a painted flame's pieces glow over half; a torch's stick not at all).
  std::vector<int> count(root.size(), 0), glowing(root.size(), 0);
  std::vector<int> piece(tris);
  for (size_t t = 0; t < tris; t++) {
    float u = 0, v = 0;
    for (size_t k = 0; k < 3; k++) {
      u += m.st[size_t(m.indices[t * 3 + k]) * 2] / 3.0f;
      v += m.st[size_t(m.indices[t * 3 + k]) * 2 + 1] / 3.0f;
    }
    const int x = std::clamp(int(u * float(skin.width)), 0, skin.width - 1);
    const int y = std::clamp(int(v * float(skin.height)), 0, skin.height - 1);
    piece[t] = find(m.source_vertex[m.indices[t * 3]]);
    count[size_t(piece[t])]++;
    if (skin.indices[size_t(y) * size_t(skin.width) + size_t(x)] >= kFullbrightFirst)
      glowing[size_t(piece[t])]++;
  }
  morph::Model out = m;
  out.indices.clear();
  for (size_t t = 0; t < tris; t++) {
    if (4 * glowing[size_t(piece[t])] >= count[size_t(piece[t])]) continue;
    out.indices.insert(out.indices.end(), m.indices.begin() + long(t * 3),
                       m.indices.begin() + long(t * 3 + 3));
  }
  // Keep only the vertices a triangle still uses, in their order.
  std::vector<int64_t> remap(m.vertex_count(), -1);
  for (const uint32_t i : out.indices) remap[i] = 0;
  uint32_t next = 0;
  out.st.clear();
  out.source_vertex.clear();
  for (uint32_t v = 0; v < m.vertex_count(); v++) {
    if (remap[v] < 0) continue;
    remap[v] = next++;
    out.st.insert(out.st.end(), {m.st[size_t(v) * 2], m.st[size_t(v) * 2 + 1]});
    out.source_vertex.push_back(m.source_vertex[v]);
  }
  for (uint32_t& i : out.indices) i = uint32_t(remap[i]);
  for (size_t f = 0; f < m.frames.size(); f++) {
    std::vector<float>& p = out.frames[f].positions;
    p.clear();
    for (uint32_t v = 0; v < m.vertex_count(); v++) {
      if (remap[v] < 0) continue;
      const float* q = &m.frames[f].positions[size_t(v) * 3];
      p.insert(p.end(), q, q + 3);
    }
  }
  return out;
}

}  // namespace ge::classic
