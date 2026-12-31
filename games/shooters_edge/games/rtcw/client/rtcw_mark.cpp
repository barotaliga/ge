// A mark, a square to each face (rtcw_mark.hpp).
//
// ge:summary The planes a mark reaches, and a cut of the kit's for each and for the curves
// ge:keywords rtcw mark decal cut_rtcw_mark planes
// ge:skill render
// ge:test tests/rtcw_mark_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_mark.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_surfaces.hpp"

namespace shooters_edge::client {

namespace {

namespace gb = ge::bsp;
namespace gc = ge::classic;

constexpr uint32_t kBare = static_cast<uint32_t>(gc::kRtcwSurfNoImpact | gc::kRtcwSurfNoMarks);
constexpr uint32_t kSurfaces = 4096;  // every one of a crowded corner's leaves
constexpr float kNone = 2;            // no surface faces a mark this squarely

struct Face {
  std::array<float, 3> n{};
  float d = 0;
};

float dot(const float (&a)[3], const std::array<float, 3>& b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// The way a flat face faces: as its map stores it, else off the first of its triangles that has
// one (counter-clockwise from in front).
std::array<float, 3> faces_to(const gb::Map& map, const gb::Surface& s) {
  std::array<float, 3> n{s.normal[0], s.normal[1], s.normal[2]};
  for (uint32_t i = s.first; n == std::array<float, 3>{} && i + 2 < s.first + s.count; i += 3) {
    const float(&a)[3] = map.vertices[map.indices[i]].pos;
    const float(&b)[3] = map.vertices[map.indices[i + 1]].pos;
    const float(&c)[3] = map.vertices[map.indices[i + 2]].pos;
    std::array<float, 3> across{};
    for (size_t k = 0; k < 3; ++k) {
      const size_t l = (k + 1) % 3, m = (k + 2) % 3;
      across[k] = (b[l] - a[l]) * (c[m] - a[m]) - (b[m] - a[m]) * (c[l] - a[l]);
    }
    const float far = std::hypot(across[0], across[1], across[2]);
    constexpr float kSliver = 1e-3f;
    if (far > kSliver) n = {across[0] / far, across[1] / far, across[2] / far};
  }
  return n;
}

// The planes of the flat faces near enough, each once.
std::vector<Face> faces_by(const gb::Map& map, const float (&at)[3], float half) {
  float lo[3], hi[3];
  const float reach = half * 2;  // the corners of a square turned any way are within it
  for (size_t i = 0; i < 3; ++i) lo[i] = at[i] - reach, hi[i] = at[i] + reach;
  constexpr uint32_t kLeaves = 256;
  std::array<uint32_t, kLeaves> leaves{};
  const uint32_t found = std::min(gb::box_leaves(map, lo, hi, leaves.data(), kLeaves), kLeaves);
  std::vector<Face> out;
  for (uint32_t n = 0; n < found; ++n) {
    const gb::Leaf& leaf = map.leaves[leaves[n]];
    for (uint32_t m = leaf.first_mark; m < leaf.first_mark + leaf.marks; ++m) {
      const gb::Surface& s = map.surfaces[map.marks[m]];
      if (s.kind != gb::SurfaceKind::planar || s.count == 0) continue;
      Face face{.n = faces_to(map, s)};
      face.d = dot(map.vertices[map.indices[s.first]].pos, face.n);
      if (std::abs(dot(at, face.n) - face.d) > half) continue;
      const bool known = std::any_of(out.begin(), out.end(), [&face](const Face& o) {
        constexpr float kSame = 0.9999f, kApart = 0.1f;
        return o.n[0] * face.n[0] + o.n[1] * face.n[1] + o.n[2] * face.n[2] > kSame &&
               std::abs(o.d - face.d) < kApart;
      });
      if (!known) out.push_back(face);
    }
  }
  return out;
}

void join(const gb::MarkCut& more, gb::MarkCut* out) {
  const auto from = static_cast<uint32_t>(out->points.size());
  for (gb::MarkPiece p : more.pieces) p.first += from, out->pieces.push_back(p);
  out->points.insert(out->points.end(), more.points.begin(), more.points.end());
}

}  // namespace

uint32_t cut_rtcw_mark(const gb::Map& map, const float (&at)[3], const float (&way)[3], float turn,
                       float half, gb::MarkCut* out) {
  out->clear();
  if (!(half > 0) || map.leaves.empty()) return 0;
  gb::MarkCut cut;
  for (const Face& face : faces_by(map, at, half)) {
    constexpr float kBehind = 0.5f, kAway = -0.5f, kTurned = 0.01f, kThick = 1;
    const float off = dot(at, face.n) - face.d, faces = dot(way, face.n);
    if (faces < kAway || (off < -kBehind && faces >= kTurned)) continue;
    // Along the mark's way by as much as it is off the face, then straight onto it.
    float middle[3], normal[3];
    for (size_t i = 0; i < 3; ++i) middle[i] = at[i] - off * way[i];
    const float still = dot(middle, face.n) - face.d;
    for (size_t i = 0; i < 3; ++i) middle[i] -= still * face.n[i], normal[i] = face.n[i];
    gb::MarkSquare square = gb::mark_square(middle, normal, turn, half);
    square.before = square.behind = kThick;
    constexpr gb::MarkRules kFlat{.bare_flags = kBare,
                                  .flat_facing = 0.99f,
                                  .curved_facing = kNone,
                                  .most_surfaces = kSurfaces};
    gb::cut_mark(map, square, kFlat, &cut);
    join(cut, out);
  }
  gb::MarkSquare square = gb::mark_square(at, way, turn, half);
  square.before = square.behind = half;
  constexpr gb::MarkRules kCurved{
      .bare_flags = kBare, .flat_facing = kNone, .most_surfaces = kSurfaces};
  gb::cut_mark(map, square, kCurved, &cut);
  join(cut, out);
  return static_cast<uint32_t>(out->pieces.size());
}

}  // namespace shooters_edge::client
