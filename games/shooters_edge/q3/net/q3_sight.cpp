// ge:summary Quake III Arena's visibility for a server: the areas' groups, reach, eyes, the mask
// ge:keywords q3 sight visibility cluster area group flood reach eye area-bits
// ge:skill net shooter brush
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/q3/net/q3_sight.hpp"

#include <algorithm>

namespace shooters_edge::net {
namespace {

namespace gb = ge::brush;

int32_t area_of(const Q3Sight& sight, const gb::Leaf& leaf) {
  if (!sight.use_areas) return 0;
  if (sight.map->family == gb::Family::v46) return leaf.area < 0 ? -1 : leaf.area;
  return leaf.area > 0 ? leaf.area : -1;
}

// Every area's group from the joins: an area takes the lowest-numbered area it reaches as its
// group, found by spreading until nothing changes.
void regroup(Q3Sight& sight) {
  const int n = sight.areas;
  sight.group.resize(size_t(n));
  for (int a = 0; a < n; a++) sight.group[size_t(a)] = a;
  for (bool changed = true; changed;) {
    changed = false;
    for (int a = 0; a < n; a++) {
      for (int b = a + 1; b < n; b++) {
        if (sight.joins[size_t(a) * size_t(n) + size_t(b)] <= 0) continue;
        int32_t& ga = sight.group[size_t(a)];
        int32_t& gb2 = sight.group[size_t(b)];
        if (ga == gb2) continue;
        ga = gb2 = std::min(ga, gb2);
        changed = true;
      }
    }
  }
}

bool row_has(const gb::Map& map, int32_t from, int32_t cluster) {
  if (cluster < 0 || cluster >= map.clusters) return false;
  const uint8_t* row = map.pvs.data() + size_t(from) * map.row_bytes;
  return (row[cluster >> 3] >> (cluster & 7)) & 1;
}

}  // namespace

void q3_sight_start(Q3Sight& sight, const ge::brush::Map* map) {
  sight = {};
  sight.map = map;
  if (!map) return;
  int32_t most = -1;
  for (const gb::Leaf& leaf : map->leaves) most = std::max(most, leaf.area);
  // A map of another family whose leaves name no area has none to tell apart.
  sight.use_areas = map->family == gb::Family::v46 || most > 0;
  sight.areas = sight.use_areas ? most + 1 : 1;
  if (sight.areas < 1) sight.areas = 1;
  sight.joins.assign(size_t(sight.areas) * size_t(sight.areas), 0);
  regroup(sight);
}

void q3_sight_join(Q3Sight& sight, int32_t a, int32_t b, bool open) {
  if (a < 0 || b < 0 || a >= sight.areas || b >= sight.areas) return;
  const int n = sight.areas;
  const size_t width = size_t(n);
  for (const size_t at : {size_t(a) * width + size_t(b), size_t(b) * width + size_t(a)}) {
    int32_t& count = sight.joins[at];
    count = open ? count + 1 : std::max(count - 1, 0);
    if (a == b) break;
  }
  regroup(sight);
}

bool q3_sight_joined(const Q3Sight& sight, int32_t a, int32_t b) {
  if (!sight.map) return true;
  if (a < 0 || b < 0 || a >= sight.areas || b >= sight.areas) return false;
  return sight.group[size_t(a)] == sight.group[size_t(b)];
}

Q3Reach q3_sight_reach(const Q3Sight& sight, ge::shooter::Vec3f lo, ge::shooter::Vec3f hi) {
  Q3Reach reach;
  if (!sight.map) {
    reach.anywhere = true;
    return reach;
  }
  constexpr uint32_t kMost = 128;
  uint32_t leaves[kMost];
  const float lo3[3] = {lo.x, lo.y, lo.z}, hi3[3] = {hi.x, hi.y, hi.z};
  const uint32_t found = std::min(gb::box_leaves(*sight.map, lo3, hi3, leaves, kMost), kMost);
  if (found == 0) return reach;
  reach.anywhere = true;
  uint32_t kept_through = found;
  for (uint32_t i = 0; i < found; i++) {
    const gb::Leaf& leaf = sight.map->leaves[leaves[i]];
    const int32_t area = area_of(sight, leaf);
    if (area >= 0) {
      if (reach.area < 0 || reach.area == area)
        reach.area = area;
      else
        reach.area2 = area;
    }
    if (kept_through == found && leaf.cluster >= 0) {
      reach.cluster[reach.clusters++] = leaf.cluster;
      if (reach.clusters == kQ3ReachClusters) kept_through = i;
    }
  }
  if (kept_through != found) reach.last_cluster = sight.map->leaves[leaves[found - 1]].cluster;
  return reach;
}

Q3Eye q3_sight_eye(const Q3Sight& sight, ge::shooter::Vec3f at) {
  Q3Eye eye;
  if (!sight.map) return eye;
  const float p[3] = {at.x, at.y, at.z};
  const gb::Leaf& leaf = sight.map->leaves[gb::leaf_at(*sight.map, p)];
  eye.area = area_of(sight, leaf);
  eye.cluster = leaf.cluster;
  return eye;
}

bool q3_sight_sees(const Q3Sight& sight, const Q3Eye& eye, const Q3Reach& reach) {
  if (!sight.map) return true;
  if (!reach.anywhere) return false;
  if (!q3_sight_joined(sight, eye.area, reach.area) &&
      !q3_sight_joined(sight, eye.area, reach.area2))
    return false;
  if (reach.clusters == 0 || eye.cluster < 0 || eye.cluster >= sight.map->clusters) return false;
  for (int i = 0; i < reach.clusters; i++)
    if (row_has(*sight.map, eye.cluster, reach.cluster[i])) return true;
  // More clusters than were kept: the numbers from the last kept one up to the last leaf's.
  if (reach.last_cluster > 0)
    for (int32_t c = reach.cluster[reach.clusters - 1]; c < reach.last_cluster; c++)
      if (row_has(*sight.map, eye.cluster, c)) return true;
  return false;
}

int q3_sight_show(const Q3Sight& sight, const Q3Eye& eye, std::span<uint8_t> mask) {
  if (!sight.map) {
    if (!mask.empty()) mask[0] = 0;
    return 1;
  }
  const int bytes = std::min<int>((sight.areas + 7) >> 3, int(mask.size()));
  for (int a = 0; a < bytes * 8; a++) {
    const bool shown = eye.area < 0 || (a < sight.areas && q3_sight_joined(sight, eye.area, a));
    if (shown) mask[size_t(a >> 3)] &= uint8_t(~(1u << (a & 7)));
  }
  return bytes;
}

}  // namespace shooters_edge::net
