// ge:summary A classic model's cache name and the model without its glowing pieces
// ge:keywords models cache model_name drop_glowing glow fullbright largest_piece unarmed
// ge:keywords without_arms swinging-arms painted_flash muzzle-flash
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

namespace {

// Each triangle's piece: triangles joined through a shared file vertex are one piece, named by a
// root file vertex (`root` sized to the file's vertices).
std::vector<int> pieces_of(const morph::Model& m, std::vector<int>& root) {
  const size_t tris = m.indices.size() / 3;
  root.assign(m.source_vertex.empty()
                  ? 0
                  : size_t(*std::max_element(m.source_vertex.begin(), m.source_vertex.end())) + 1,
              0);
  for (size_t i = 0; i < root.size(); i++) root[i] = int(i);
  auto find = [&](int x) {
    while (root[size_t(x)] != x) x = root[size_t(x)] = root[size_t(root[size_t(x)])];
    return x;
  };
  for (size_t t = 0; t < tris; t++) {
    const int a = find(m.source_vertex[m.indices[t * 3]]);
    for (size_t k = 1; k < 3; k++) root[size_t(find(m.source_vertex[m.indices[t * 3 + k]]))] = a;
  }
  std::vector<int> piece(tris);
  for (size_t t = 0; t < tris; t++) piece[t] = find(m.source_vertex[m.indices[t * 3]]);
  return piece;
}

// The model with only the triangles `keep` says (one flag a triangle), and only the vertices they
// still use, in their order.
morph::Model keep_triangles(const morph::Model& m, const std::vector<bool>& keep) {
  morph::Model out = m;
  out.indices.clear();
  for (size_t t = 0; t < keep.size(); t++) {
    if (!keep[t]) continue;
    out.indices.insert(out.indices.end(), m.indices.begin() + long(t * 3),
                       m.indices.begin() + long(t * 3 + 3));
  }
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

}  // namespace

morph::Model drop_glowing(const morph::Model& m) {
  if (m.skins.empty()) return m;
  const morph::Skin& skin = m.skins[0];
  const size_t tris = m.indices.size() / 3;
  std::vector<int> root;
  const std::vector<int> piece = pieces_of(m, root);
  // A triangle glows when its skin is fullbright at its middle; a piece goes when a quarter of
  // its triangles glow (a painted flame's pieces glow over half; a torch's stick not at all).
  std::vector<int> count(root.size(), 0), glowing(root.size(), 0);
  for (size_t t = 0; t < tris; t++) {
    float u = 0, v = 0;
    for (size_t k = 0; k < 3; k++) {
      u += m.st[size_t(m.indices[t * 3 + k]) * 2] / 3.0f;
      v += m.st[size_t(m.indices[t * 3 + k]) * 2 + 1] / 3.0f;
    }
    const int x = std::clamp(int(u * float(skin.width)), 0, skin.width - 1);
    const int y = std::clamp(int(v * float(skin.height)), 0, skin.height - 1);
    count[size_t(piece[t])]++;
    if (skin.indices[size_t(y) * size_t(skin.width) + size_t(x)] >= kFullbrightFirst)
      glowing[size_t(piece[t])]++;
  }
  std::vector<bool> keep(tris);
  for (size_t t = 0; t < tris; t++)
    keep[t] = 4 * glowing[size_t(piece[t])] < count[size_t(piece[t])];
  return keep_triangles(m, keep);
}

morph::Model largest_piece(const morph::Model& m) {
  const size_t tris = m.indices.size() / 3;
  if (tris == 0) return m;
  std::vector<int> root;
  const std::vector<int> piece = pieces_of(m, root);
  std::vector<int> count(root.size(), 0);
  for (const int p : piece) count[size_t(p)]++;
  // The most triangles wins; a tie goes to the piece named first.
  int best = piece[0];
  for (const int p : piece)
    if (count[size_t(p)] > count[size_t(best)]) best = p;
  std::vector<bool> keep(tris);
  for (size_t t = 0; t < tris; t++) keep[t] = piece[t] == best;
  return keep_triangles(m, keep);
}

PaintedFlash painted_flash(const morph::Model& m) {
  constexpr float kGrows = 3, kLeast = 6;
  std::vector<int> root;
  const std::vector<int> piece = pieces_of(m, root);
  std::vector<int> seen;
  for (const int p : piece)
    if (std::find(seen.begin(), seen.end(), p) == seen.end()) seen.push_back(p);
  if (seen.size() < 2 || m.frames.size() < 3) return {};
  for (const int p : seen) {
    PaintedFlash out;
    for (size_t t = 0; t < piece.size(); t++)
      if (piece[t] == p)
        out.vertices.insert(out.vertices.end(), &m.indices[t * 3], &m.indices[t * 3] + 3);
    std::sort(out.vertices.begin(), out.vertices.end());
    out.vertices.erase(std::unique(out.vertices.begin(), out.vertices.end()), out.vertices.end());
    std::vector<float> length;  // its longest side on each frame
    for (const morph::Frame& f : m.frames) {
      float longest = 0;
      for (size_t axis = 0; axis < 3; axis++) {
        float low = 1e9f, high = -1e9f;
        for (const uint32_t v : out.vertices) {
          low = std::min(low, f.positions[size_t(v) * 3 + axis]);
          high = std::max(high, f.positions[size_t(v) * 3 + axis]);
        }
        longest = std::max(longest, high - low);
      }
      length.push_back(longest);
    }
    std::vector<float> sorted = length;
    std::nth_element(sorted.begin(), sorted.begin() + long(sorted.size() / 2), sorted.end());
    const float out_at = std::max(kLeast, kGrows * sorted[sorted.size() / 2]);
    if (std::count_if(length.begin(), length.end(), [&](float l) { return l >= out_at; }) != 1)
      continue;
    out.frame = int(std::max_element(length.begin(), length.end()) - length.begin());
    if (out.frame == 0) continue;
    out.ahead = out.frame - 1;
    return out;
  }
  return {};
}

namespace {

// A frame the figure stands, runs or walks in (`ArmsCut::side`).
bool moves_in(const morph::Frame& f) {
  for (const std::string_view w : {"stand", "stnd", "run", "walk"})
    if (f.name.find(w) != std::string::npos) return true;
  return false;
}

}  // namespace

morph::Model without_arms(const morph::Model& m, const ArmsCut& cut) {
  const size_t tris = m.indices.size() / 3;
  if (tris == 0 || m.frames.empty()) return m;
  const morph::Frame* stand = &m.frames[0];
  for (const morph::Frame& f : m.frames)
    if (f.name.starts_with("stand")) {
      stand = &f;
      break;
    }
  std::vector<const morph::Frame*> moving;
  for (const morph::Frame& f : m.frames)
    if (moves_in(f)) moving.push_back(&f);
  // The middle of triangle `t` on frame `f`.
  const auto middle = [&](size_t t, const morph::Frame& f, int axis) {
    float sum = 0;
    for (size_t c = 0; c < 3; c++)
      sum += f.positions[size_t(m.indices[t * 3 + c]) * 3 + size_t(axis)];
    return sum / 3;
  };
  std::vector<bool> keep(tris, true);
  for (size_t t = 0; t < tris; t++) {
    if (middle(t, *stand, 0) > cut.ahead && middle(t, *stand, 2) > cut.above) {
      keep[t] = false;
      continue;
    }
    for (const morph::Frame* f : moving) {
      const float out = middle(t, *f, 1);
      if ((out > cut.side || out < -cut.side) && middle(t, *f, 2) > cut.side_above) {
        keep[t] = false;
        break;
      }
    }
  }
  return keep_triangles(m, keep);
}

}  // namespace ge::classic
