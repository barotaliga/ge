// ge:summary A thin rounded strip along each sharp edge of a held gun, for the light glass catches
// ge:keywords glass_edges glass_edges_as_hands ends_in_glass_edge bevel crease edge-strips cloak
// ge:skill held-weapons
// ge:test tests/shooters_edge_glass_edges_test.cpp
#include "shooters_edge/client/glass_edges.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/view/held_run.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;

// The strips: how wide on each side, how far over the surface (metres), and the cosine two sides
// meet under to be sharp (35 degrees).
constexpr float kStripWide = float(0.05 * ge::brush::kUnitM);
constexpr float kStripLift = float(0.02 * ge::brush::kUnitM);
constexpr float kStripSharp = 0.82f;
// A strip's six corners as two bands with the ridge between, wound as its first side.
constexpr std::array<uint32_t, 12> kBands{2, 3, 1, 2, 1, 0, 4, 5, 3, 4, 3, 2};

size_t weight(const ge::viewmodel::HeldModel& m) {
  return m.frames.size() * m.vertex_count() * view::kPoseVertexBytes;
}

}  // namespace

void glass_edges(ge::viewmodel::HeldModel& gun) {
  if (gun.frames.empty()) return;
  const std::vector<float>& rest = gun.frames[0].positions;
  const auto at = [](const std::vector<float>& v, size_t i) {
    return sh::Vec3f{v[i * 3], v[i * 3 + 1], v[i * 3 + 2]};
  };
  // The corners that stand in one place are one, however many skins or smooth groups meet there.
  std::map<std::array<int32_t, 3>, uint32_t> places;
  std::vector<uint32_t> place(gun.vertex_count());
  for (uint32_t v = 0; v < place.size(); ++v) {
    const sh::Vec3f p = at(rest, v);
    const auto cell = [](float x) { return int32_t(std::lround(x * 1e5f)); };
    place[v] = places.try_emplace({cell(p.x), cell(p.y), cell(p.z)}, v).first->second;
  }
  struct Side {
    uint32_t a, b, far;  // the edge's corners and the triangle's third, in its own order
  };
  std::map<std::pair<uint32_t, uint32_t>, std::vector<Side>> edges;
  for (size_t t = 0; t + 2 < gun.indices.size(); t += 3) {
    for (size_t k = 0; k < 3; ++k) {
      const Side s{gun.indices[t + k], gun.indices[t + (k + 1) % 3], gun.indices[t + (k + 2) % 3]};
      edges[std::minmax(place[s.a], place[s.b])].push_back(s);
    }
  }
  const auto unit = [](sh::Vec3f v) {
    const float n = sh::length(v);
    return n > 0 ? v * (1 / n) : v;
  };
  // A side's way out, and its way in from the edge no farther than a third of the triangle.
  struct Lie {
    sh::Vec3f out, in;
  };
  const auto lie = [&](const std::vector<float>& p, const std::vector<float>& n, const Side& s) {
    const sh::Vec3f a = at(p, s.a), along = unit(at(p, s.b) - a), to = at(p, s.far) - a;
    const sh::Vec3f in = to - along * sh::dot(to, along);
    sh::Vec3f out = unit(sh::cross(along, in));
    if (sh::dot(out, at(n, s.a) + at(n, s.b) + at(n, s.far)) < 0) out = out * -1.0f;
    return Lie{out, unit(in) * std::min(kStripWide, sh::length(in) / 3)};
  };
  std::vector<std::pair<Side, Side>> sharp;
  for (const auto& [ends, sides] : edges) {
    if (sides.size() != 2 || ends.first == ends.second) continue;
    const Lie one = lie(rest, gun.frames[0].normals, sides[0]);
    const Lie two = lie(rest, gun.frames[0].normals, sides[1]);
    if (sh::dot(one.out, two.out) < kStripSharp) sharp.push_back({sides[0], sides[1]});
  }
  const auto put = [](std::vector<float>& v, size_t i, sh::Vec3f p) {
    v[i * 3] = p.x;
    v[i * 3 + 1] = p.y;
    v[i * 3 + 2] = p.z;
  };
  // Six corners an edge: its two ends out on the side of `one`, on the ridge, on the side of `two`.
  const size_t first = gun.vertex_count(), count = first + sharp.size() * 6;
  if (!gun.uv.empty()) gun.uv.resize(count * 2);
  if (!gun.colour.empty()) gun.colour.resize(count * 3);
  for (size_t e = 0; e < sharp.size(); ++e) {
    const Side& one = sharp[e].first;
    const uint32_t v = uint32_t(first + e * 6);
    for (const uint32_t k : kBands) gun.indices.push_back(v + k);
    for (uint32_t k = 0; k < 6; ++k) {
      const uint32_t from = k % 2 == 0 ? one.a : one.b;
      for (uint32_t c = 0; c < 2 && !gun.uv.empty(); ++c)
        gun.uv[(v + k) * 2 + c] = gun.uv[from * 2 + c];
      if (!gun.colour.empty()) put(gun.colour, v + k, at(gun.colour, from));
    }
  }
  for (ge::viewmodel::HeldFrame& f : gun.frames) {
    f.positions.resize(count * 3);
    f.normals.resize(count * 3);
    for (size_t e = 0; e < sharp.size(); ++e) {
      const auto& [one, two] = sharp[e];
      const Lie i = lie(f.positions, f.normals, one), j = lie(f.positions, f.normals, two);
      const sh::Vec3f ridge = unit(i.out + j.out);
      const sh::Vec3f off[3] = {i.in + i.out * kStripLift, ridge * kStripLift,
                                j.in + j.out * kStripLift};
      const sh::Vec3f out[3] = {i.out, ridge, j.out};
      for (size_t k = 0; k < 6; ++k) {
        const size_t v = first + e * 6 + k;
        put(f.positions, v, at(f.positions, k % 2 == 0 ? one.a : one.b) + off[k / 2]);
        put(f.normals, v, out[k / 2]);
      }
    }
  }
}

void glass_edges_as_hands(std::span<ge::viewmodel::HeldModel> set, size_t bytes) {
  size_t weigh = 0;
  for (const ge::viewmodel::HeldModel& m : set) weigh += weight(m);
  for (ge::viewmodel::HeldModel& m : set) {
    if (m.frames.empty() || !m.hand.empty()) continue;
    ge::viewmodel::HeldModel edged = m;
    glass_edges(edged);
    const size_t now = weigh - weight(m) + weight(edged);
    if (now > bytes || edged.indices.size() == m.indices.size()) continue;
    weigh = now;
    edged.hand.assign(edged.indices.size() / 3, 1);
    std::fill_n(edged.hand.begin(), m.indices.size() / 3, uint8_t{0});
    if (!edged.flame.empty()) edged.flame.resize(edged.hand.size(), 0);
    m = std::move(edged);
  }
}

bool ends_in_glass_edge(const ge::viewmodel::HeldModel& m) {
  const size_t n = m.indices.size();
  if (n < kBands.size() || m.vertex_count() < 6 || m.hand.size() * 3 != n || m.hand.back() == 0)
    return false;
  const uint32_t v = m.vertex_count() - 6;
  for (size_t k = 0; k < kBands.size(); ++k)
    if (m.indices[n - kBands.size() + k] != v + kBands[k]) return false;
  return true;
}

float glass_edge_light(float cloak, float falter) {
  constexpr float kFrom = 0.9f;  // the last of the sweep, when the muzzle's tip alone is solid
  return kGlassEdgeLight * std::clamp((cloak - kFrom) / (1 - kFrom), 0.0f, 1.0f) *
         std::clamp(1 - falter, 0.0f, 1.0f);
}

}  // namespace shooters_edge::client
