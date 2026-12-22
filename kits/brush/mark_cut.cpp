// A mark cut out of a map's surfaces: mark_cut.hpp.
//
// ge:summary The mark cutter: the square's frame, the surfaces its box reaches, each triangle
// ge:summary trimmed in that frame
// ge:keywords mark-cut cut_mark mark_square trim convex-polygon frame
// ge:skill brush
// ge:test tests/brush_mark_cut_test.cpp
#include "brush/mark_cut.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "core/libm/libm.hpp"

namespace ge::brush {

namespace {

constexpr double kRadians = 3.14159265358979323846 / 180.0;
constexpr uint32_t kLeafRoom = 256;

float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

void cross3(const float a[3], const float b[3], float out[3]) {
  out[0] = a[1] * b[2] - a[2] * b[1];
  out[1] = a[2] * b[0] - a[0] * b[2];
  out[2] = a[0] * b[1] - a[1] * b[0];
}

bool make_unit(float v[3]) {
  const float len = std::sqrt(dot3(v, v));
  if (!(len > 0)) return false;
  for (int k = 0; k < 3; ++k) v[k] /= len;
  return true;
}

// A corner while it is trimmed: where it is in the world, and in the square's frame (across,
// down, depth), each measured from the square's middle.
struct Corner {
  float pos[3];
  float in[3];
};

// A triangle trimmed by six bounds grows by at most a corner a bound.
using Ring = std::array<Corner, 9>;

// `ring`'s `count` corners with everything past `bound` on frame axis `axis` cut away (`keep`
// +1: what lies at or below the bound stays; -1: at or above); the corners left, in `out`.
uint32_t trim(const Ring& ring, uint32_t count, int axis, float bound, float keep, Ring& out) {
  uint32_t left = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const Corner& here = ring[i];
    const Corner& next = ring[(i + 1) % count];
    const float over_here = (here.in[axis] - bound) * keep;
    const float over_next = (next.in[axis] - bound) * keep;
    if (over_here <= 0) out[left++] = here;
    // A corner on the bound itself is kept as it is; an edge that crosses the bound gets a
    // corner where it does.
    if (over_here == 0 || over_next == 0 || (over_here < 0) == (over_next < 0)) continue;
    const float share = over_here / (over_here - over_next);
    Corner& made = out[left++];
    for (int k = 0; k < 3; ++k) {
      made.pos[k] = here.pos[k] + share * (next.pos[k] - here.pos[k]);
      made.in[k] = here.in[k] + share * (next.in[k] - here.in[k]);
    }
    made.in[axis] = bound;
  }
  return left;
}

// Whether the box round `s`'s corners meets the box `lo`-`hi`.
bool meets(const Map& map, const Surface& s, const float lo[3], const float hi[3]) {
  bool past[3] = {false, false, false}, under[3] = {false, false, false};
  for (uint32_t i = s.first; i < s.first + s.count; ++i) {
    const float* pos = map.vertices[map.indices[i]].pos;
    bool all = true;
    for (int k = 0; k < 3; ++k) {
      past[k] = past[k] || pos[k] >= lo[k];
      under[k] = under[k] || pos[k] <= hi[k];
      all = all && past[k] && under[k];
    }
    if (all) return true;
  }
  return false;
}

// The world's surfaces the square's box meets that may take a mark, each once, in the map's order.
std::vector<uint32_t> surfaces_reached(const Map& map, const MarkSquare& sq,
                                       const MarkRules& rules) {
  float lo[3], hi[3];
  for (int k = 0; k < 3; ++k) {
    const float reach = sq.half * (std::fabs(sq.across[k]) + std::fabs(sq.down[k]));
    const float near = sq.at[k] - sq.before * sq.into[k], far = sq.at[k] + sq.behind * sq.into[k];
    lo[k] = std::min(near, far) - reach;
    hi[k] = std::max(near, far) + reach;
  }
  uint32_t leaves[kLeafRoom];
  const uint32_t found = std::min(box_leaves(map, lo, hi, leaves, kLeafRoom), kLeafRoom);
  std::vector<uint32_t> reached;
  for (uint32_t n = 0; n < found; ++n) {
    const Leaf& leaf = map.leaves[leaves[n]];
    for (uint32_t m = 0; m < leaf.marks; ++m) {
      const uint32_t index = map.marks[leaf.first_mark + m];
      const Surface& s = map.surfaces[index];
      if (s.kind == SurfaceKind::mesh || s.kind == SurfaceKind::sky) continue;
      const Texture& tex = map.textures[s.texture];
      if ((tex.flags & rules.bare_flags) != 0 || (tex.contents & rules.bare_contents) != 0) {
        continue;
      }
      reached.push_back(index);
    }
  }
  std::sort(reached.begin(), reached.end());
  reached.erase(std::unique(reached.begin(), reached.end()), reached.end());
  size_t kept = 0;
  for (const uint32_t index : reached) {
    if (kept >= rules.most_surfaces) break;
    if (meets(map, map.surfaces[index], lo, hi)) reached[kept++] = index;
  }
  reached.resize(kept);
  return reached;
}

}  // namespace

MarkSquare mark_square(const float at[3], const float normal[3], float degrees, float half) {
  MarkSquare sq;
  std::copy_n(at, 3, sq.at);
  sq.half = half;
  float out[3] = {normal[0], normal[1], normal[2]};
  if (!make_unit(out)) return sq;
  for (int k = 0; k < 3; ++k) sq.into[k] = -out[k];
  // Two axes square to the normal, off the world axis the normal leans on least.
  int least = 0;
  for (int k = 1; k < 3; ++k) {
    if (std::fabs(out[k]) < std::fabs(out[least])) least = k;
  }
  float axis[3] = {0, 0, 0};
  axis[least] = 1;
  float first[3], second[3];
  cross3(out, axis, first);
  make_unit(first);
  cross3(first, out, second);
  // And the pair turned in the surface's own plane. A picture is not the same both ways up (a
  // shadow's blob sits off its middle), so the hand of the pair is part of how a mark looks:
  // seen from in front with `across` to the right, `down` points down (across x down = into).
  const auto c = float(core::libm::cos(double(degrees) * kRadians));
  const auto s = float(core::libm::sin(double(degrees) * kRadians));
  for (int k = 0; k < 3; ++k) {
    sq.across[k] = c * first[k] - s * second[k];
    sq.down[k] = c * second[k] + s * first[k];
  }
  return sq;
}

uint32_t cut_mark(const Map& map, const MarkSquare& sq, const MarkRules& rules, MarkCut* out) {
  out->clear();
  if (!(sq.half > 0) || dot3(sq.into, sq.into) == 0 || map.leaves.empty()) return 0;
  const float* frame[3] = {sq.across, sq.down, sq.into};
  const float lows[3] = {-sq.half, -sq.half, -sq.before};
  const float highs[3] = {sq.half, sq.half, sq.behind};
  const float to_picture = 0.5f / sq.half;

  for (const uint32_t index : surfaces_reached(map, sq, rules)) {
    const Surface& s = map.surfaces[index];
    const bool curved = s.kind == SurfaceKind::patch;
    const bool own_normal = !curved && dot3(s.normal, s.normal) > 0;
    // A flat face that stores its normal is asked once for all its triangles.
    if (own_normal && -dot3(s.normal, sq.into) < rules.flat_facing) continue;
    for (uint32_t i = s.first; i + 2 < s.first + s.count; i += 3) {
      Ring ring, spare;
      for (uint32_t c = 0; c < 3; ++c) {
        const Vertex& v = map.vertices[map.indices[i + c]];
        float from_middle[3];
        for (int k = 0; k < 3; ++k) {
          ring[c].pos[k] = v.pos[k];
          from_middle[k] = v.pos[k] - sq.at[k];
        }
        for (int a = 0; a < 3; ++a) ring[c].in[a] = dot3(from_middle, frame[a]);
      }
      if (!own_normal) {
        float ab[3], ac[3], faces[3];
        for (int k = 0; k < 3; ++k) {
          ab[k] = ring[1].pos[k] - ring[0].pos[k];
          ac[k] = ring[2].pos[k] - ring[0].pos[k];
        }
        cross3(ab, ac, faces);
        if (!make_unit(faces)) continue;
        const float squarely = -dot3(faces, sq.into);
        if (curved ? !(squarely > rules.curved_facing) : squarely < rules.flat_facing) continue;
      }
      uint32_t count = 3;
      for (int a = 0; a < 3 && count >= 3; ++a) {
        count = trim(ring, count, a, lows[a], -1, spare);
        if (count < 3) break;
        count = trim(spare, count, a, highs[a], 1, ring);
      }
      if (count < 3) continue;
      if (out->points.size() + count > rules.most_points) continue;
      out->pieces.push_back({uint32_t(out->points.size()), count});
      for (uint32_t c = 0; c < count; ++c) {
        MarkPoint p;
        std::copy_n(ring[c].pos, 3, p.pos);
        p.s = 0.5f + ring[c].in[0] * to_picture;
        p.t = 0.5f + ring[c].in[1] * to_picture;
        out->points.push_back(p);
      }
      if (out->pieces.size() >= rules.most_pieces) return uint32_t(out->pieces.size());
    }
  }
  return uint32_t(out->pieces.size());
}

}  // namespace ge::brush
