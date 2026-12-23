// See fallen_shape.hpp.
//
// ge:summary Works out a fallen body's cut triangles, its carried vertices and their normals
// ge:keywords ragdoll fallen cut_fallen carry_fallen carry_skin carry_raw lay_bare weld stump
// ge:skill render shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/client/fallen_shape.hpp"

#include <algorithm>
#include <cmath>

#include "detail/vec.hpp"

namespace shooters_edge::client {

namespace rg = ge::ragdoll;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::cross;
using ge::detail::length;
using ge::detail::mul;
using ge::detail::sub;

namespace {

Vec3 unit(const Vec3& n, double sign) {
  const double l = length(n);
  return l > 1e-15 ? mul(n, sign / l) : Vec3{0, 1, 0};
}

// Each triangle's normal, by its area, on its corners' `slot`s.
template <typename Slot>
void face_normals(std::span<const Vec3> at, std::span<const uint32_t> tris, std::span<Vec3> out,
                  Slot slot) {
  for (size_t i = 0; i + 2 < tris.size(); i += 3) {
    const uint32_t a = tris[i], b = tris[i + 1], c = tris[i + 2];
    const Vec3 n = cross(sub(at[b], at[a]), sub(at[c], at[a]));
    for (const uint32_t v : {a, b, c}) {
      Vec3& sum = out[slot(v)];
      sum = add(sum, n);
    }
  }
}

}  // namespace

bool cut_fallen(const Fallen& b, FallenShape& s) {
  if (s.body == b.serial && s.cut == b.cut && s.hangs == b.hangs) return false;
  if (s.body != b.serial) s = FallenShape{};
  s.body = b.serial;
  s.cut = b.cut;
  s.hangs = b.hangs;
  if (b.cut == 0 && b.hangs == 0) return true;
  const Makeup& made = *b.makeup;
  const rg::Carving& g = made.carving;
  if (!s.bare) {
    s.raw = rg::lay_bare(g, made.hide, b.pelt);
    s.bare = true;
  }
  rg::raw_index(g, b.corpse, s.index);
  s.through.assign(made.tris.size() / 3, 0);
  for (size_t t = 0; t < s.index.source.size(); t++)
    for (size_t k = 0; k < 3; k++)
      if (s.index.skin[t * 3 + k] >= g.verts) s.through[s.index.source[t]] = 1;
  // The stumps' own vertices, only those shown, one after another.
  s.stumps.clear();
  s.stump_index.clear();
  std::vector<uint32_t> placed(g.stump_uv.size(), ~0u);
  for (const uint32_t v : s.index.stumps) {
    const size_t k = v - g.stump_verts;
    if (placed[k] == ~0u) {
      placed[k] = uint32_t(s.stumps.size());
      s.stumps.push_back(v);
    }
    s.stump_index.push_back(placed[k]);
  }
  return true;
}

std::span<const uint32_t> skin_triangles(const Fallen& b, const FallenShape& s) {
  return s.torn() ? std::span<const uint32_t>(s.index.skin)
                  : std::span<const uint32_t>(b.makeup->tris);
}

void stump_corners(const Fallen& b, const FallenShape& s, std::vector<float>& uv) {
  const rg::Carving& g = b.makeup->carving;
  uv.clear();
  uv.reserve(s.stumps.size() * 2);
  for (const uint32_t v : s.stumps) {
    const std::array<float, 2>& at = g.stump_uv[v - g.stump_verts];
    uv.insert(uv.end(), {at[0], at[1]});
  }
}

void carry_fallen(const Fallen& b, const FallenShape& s, FallenPose& out) {
  const Makeup& made = *b.makeup;
  const rg::Carving& g = made.carving;
  const size_t n = g.verts, all = n + g.cut.size();
  const bool torn = s.torn();
  out.at.resize(torn ? g.total() : all);
  rg::carry_skin(made.hide, b.pelt, b.corpse, std::span(out.at).first(n));
  if (torn) {
    rg::carry_raw(g, s.raw, b.corpse, out.at);
  } else {
    // Drawn by none of its triangles yet: kept on the skin.
    for (size_t i = 0; i < g.cut.size(); i++) out.at[n + i] = out.at[g.cut[i].of[0]];
  }
  // Smooth across the skin's seams (its welds) and up to a cut's edge.
  const std::vector<uint32_t>& weld = made.hide.weld;
  out.normal.assign(all, Vec3{0, 0, 0});
  face_normals(std::span<const Vec3>(out.at).first(all), skin_triangles(b, s), out.normal,
               [&](uint32_t v) { return v < n ? weld[v] : v; });
  for (size_t v = 0; v < n; v++)
    if (weld[v] != v) out.normal[v] = out.normal[weld[v]];
  const double sign = g.outward;
  for (Vec3& v : out.normal) v = unit(v, sign);

  out.inner.resize(torn ? s.stumps.size() : 0);
  for (size_t i = 0; i < out.inner.size(); i++) out.inner[i] = out.at[s.stumps[i]];
  out.inner_normal.assign(out.inner.size(), Vec3{0, 0, 0});
  if (out.inner.empty()) return;
  face_normals(out.inner, s.stump_index, out.inner_normal, [](uint32_t v) { return v; });
  for (Vec3& v : out.inner_normal) v = unit(v, sign);
}

}  // namespace shooters_edge::client
