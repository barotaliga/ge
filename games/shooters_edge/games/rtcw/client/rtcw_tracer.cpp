// A line through a map's tree of leaves (rtcw_tracer.hpp).
//
// ge:summary The first leaf of asked contents on a line, the face before it and what it is made of
// ge:keywords rtcw tracer leaf-tree line-trace sky surface-class
// ge:skill render
// ge:test tests/rtcw_tracer_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_tracer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "shooters_edge/client/world/face_hit.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_surfaces.hpp"

namespace shooters_edge::client {

namespace {

namespace gb = ge::bsp;
namespace gc = ge::classic;

constexpr int32_t kSkyLeaf = -6;

int32_t contents_of(const gb::Leaf& leaf) {
  constexpr int32_t kWater = -3, kSlime = -4, kLava = -5;
  switch (leaf.contents) {
    case kWater:
      return gc::kRtcwWater;
    case kSlime:
      return gc::kRtcwSlime;
    case kLava:
      return gc::kRtcwLava;
    default:
      return leaf.solid || leaf.contents == kSkyLeaf ? gc::kRtcwSolid : 0;
  }
}

struct Line {
  const gb::Map& map;
  const float *from, *to;
  int32_t mask;

  float off(const gb::Plane& p, float part) const {
    float sum = -p.d;
    for (size_t i = 0; i < 3; ++i) sum += p.n[i] * std::lerp(from[i], to[i], part);
    return sum;
  }
};

struct Met {
  const gb::Leaf* leaf = nullptr;
  float part = 1;
  const gb::Plane* plane = nullptr;  // crossed last on the way in; null: it began in there
  bool behind = false;               // it came from behind that plane
};

// The part `begins`..`ends` of the line, below `node`: true once it is met.
bool walk(const Line& line, int32_t node, float begins, float ends, Met& met) {
  while (node >= 0) {
    const gb::Node& at = line.map.nodes[static_cast<size_t>(node)];
    const gb::Plane& plane = line.map.planes[at.plane];
    const float first = line.off(plane, begins), last = line.off(plane, ends);
    if ((first < 0) == (last < 0)) {
      node = at.child[first < 0 ? 1 : 0];
      continue;
    }
    const float cut = begins + (ends - begins) * (first / (first - last));
    const bool behind = first < 0;
    if (walk(line, at.child[behind ? 1 : 0], begins, cut, met)) return true;
    met.plane = &plane, met.behind = behind;
    begins = cut;
    node = at.child[behind ? 0 : 1];
  }
  const gb::Leaf& leaf = line.map.leaves[static_cast<size_t>(-1 - node)];
  if ((contents_of(leaf) & line.mask) == 0) return false;
  met.leaf = &leaf, met.part = begins;
  return true;
}

int32_t made_of(const gb::Map& map, const float* from, const float* at) {
  using Class = ge::detail::SurfaceClass;
  uint32_t texture = 0;
  ge::shooter::Vec3f normal;
  Class kind = Class::unknown;
  float light[3], st[2];
  if (!face_hit(map, {from[0], from[1], from[2]}, {at[0], at[1], at[2]}, &texture, &normal, &kind,
                light, st))
    return 0;
  switch (kind) {
    case Class::metal:
      return gc::kRtcwSurfMetal;
    case Class::wood:
      return gc::kRtcwSurfWood;
    case Class::tile:
      return gc::kRtcwSurfCeramic;
    case Class::grass:
    case Class::dirt:
      return gc::kRtcwSurfGrass;
    case Class::sand:
      return gc::kRtcwSurfGravel;
    default:
      return 0;
  }
}

}  // namespace

gb::Trace RtcwTracer::trace(const float* from, const float* to, const float* low, const float* high,
                            int32_t mask) const {
  if (brushes_ != nullptr) return brushes_->trace(from, to, low, high, mask);
  gb::Trace out;
  std::copy_n(to, 3, out.end);
  if (map_->nodes.empty()) return out;
  Met met;
  const auto root = static_cast<int32_t>(map_->models.empty() ? 0 : map_->models[0].head_node);
  if (!walk({*map_, from, to, mask}, root, 0, 1, met)) return out;
  out.contents = contents_of(*met.leaf);
  if (met.plane == nullptr || met.part <= 0) {
    out.fraction = 0;
    out.start_solid = true;
    std::copy_n(from, 3, out.end);
    if (met.plane == nullptr) return out;
  }
  out.plane = *met.plane;
  if (met.behind) {
    for (float& n : out.plane.n) n = -n;
    out.plane.d = -out.plane.d;
  }
  // It stops as far short of the face as this game's own.
  constexpr auto kShort = static_cast<float>(gb::kTraceEpsilonQ3);
  float way[3], into = 0;
  for (size_t i = 0; i < 3; ++i) {
    way[i] = to[i] - from[i];
    into -= way[i] * out.plane.n[i];
  }
  out.fraction = std::clamp(met.part - (into > 0 ? kShort / into : 0), 0.0f, 1.0f);
  for (size_t i = 0; i < 3; ++i) out.end[i] = from[i] + way[i] * out.fraction;
  if (met.leaf->contents == kSkyLeaf)
    out.flags = gc::kRtcwSurfSky | gc::kRtcwSurfNoImpact;
  else if (out.contents == gc::kRtcwSolid && !out.start_solid)
    out.flags = made_of(*map_, from, out.end);
  return out;
}

int32_t RtcwTracer::contents(const float* at) const {
  if (brushes_ != nullptr) return brushes_->contents(at);
  Met met;
  if (map_->nodes.empty()) return 0;
  const auto root = static_cast<int32_t>(map_->models.empty() ? 0 : map_->models[0].head_node);
  constexpr int32_t kAny = ~0;
  return walk({*map_, at, at, kAny}, root, 0, 1, met) ? contents_of(*met.leaf) : 0;
}

}  // namespace shooters_edge::client
