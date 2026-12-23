// ge:summary A server's visibility: the areas' groups, reach, eyes, the mask
// ge:keywords sight visibility cluster area group flood reach eye area-bits
// ge:skill gen3 net brush
// ge:test tests/gen3_sight_test.cpp
#include "gen3/sight.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ge::gen3 {
namespace {

namespace gb = ge::brush;

int32_t area_of(const Sight& sight, const gb::Leaf& leaf) {
  if (!sight.use_areas) return 0;
  if (sight.map->family == gb::Family::v46) return leaf.area < 0 ? -1 : leaf.area;
  return leaf.area > 0 ? leaf.area : -1;
}

// Every area's group from the joins: an area takes the lowest-numbered area it reaches as its
// group, found by spreading until nothing changes.
void regroup(Sight& sight) {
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

// The cluster of the last leaf in the box that lies in one, of all `touched` leaves: a box may be
// in more than are listed for its areas.
int32_t last_cluster_of(const gb::Map& map, const float lo[3], const float hi[3],
                        uint32_t touched) {
  std::vector<uint32_t> all(touched);
  gb::box_leaves(map, lo, hi, all.data(), touched);
  for (size_t i = all.size(); i-- > 0;)
    if (const int32_t cluster = map.leaves[all[i]].cluster; cluster >= 0) return cluster;
  return 0;
}

}  // namespace

void sight_start(Sight& sight, const ge::brush::Map* map) {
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

void sight_join(Sight& sight, int32_t a, int32_t b, bool open) {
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

bool sight_joined(const Sight& sight, int32_t a, int32_t b) {
  if (!sight.map) return true;
  if (a < 0 || b < 0 || a >= sight.areas || b >= sight.areas) return false;
  return sight.group[size_t(a)] == sight.group[size_t(b)];
}

SightReach sight_reach(const Sight& sight, ge::shooter::Vec3f lo, ge::shooter::Vec3f hi) {
  SightReach reach;
  if (!sight.map) {
    reach.anywhere = true;
    return reach;
  }
  constexpr uint32_t kMost = 128;
  uint32_t leaves[kMost];
  // A box whose far side only touches an axis's plane is behind it and not in front as well.
  constexpr float kDown = -std::numeric_limits<float>::infinity();
  const float lo3[3] = {lo.x, lo.y, lo.z};
  const float hi3[3] = {std::nextafter(hi.x, kDown), std::nextafter(hi.y, kDown),
                        std::nextafter(hi.z, kDown)};
  const uint32_t touched = gb::box_leaves(*sight.map, lo3, hi3, leaves, kMost);
  const uint32_t found = std::min(touched, kMost);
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
      if (reach.clusters == kSightClusters) kept_through = i;
    }
  }
  if (kept_through != found) reach.last_cluster = last_cluster_of(*sight.map, lo3, hi3, touched);
  return reach;
}

SightEye sight_eye(const Sight& sight, ge::shooter::Vec3f at) {
  SightEye eye;
  if (!sight.map) return eye;
  const float p[3] = {at.x, at.y, at.z};
  const gb::Leaf& leaf = sight.map->leaves[gb::leaf_at(*sight.map, p)];
  eye.area = area_of(sight, leaf);
  eye.cluster = leaf.cluster;
  return eye;
}

bool sight_sees(const Sight& sight, const SightEye& eye, const SightReach& reach) {
  if (!sight.map) return true;
  if (!reach.anywhere) return false;
  if (!sight_joined(sight, eye.area, reach.area) && !sight_joined(sight, eye.area, reach.area2))
    return false;
  if (reach.clusters == 0 || eye.cluster < 0 || eye.cluster >= sight.map->clusters) return false;
  for (int i = 0; i < reach.clusters; i++)
    if (row_has(*sight.map, eye.cluster, reach.cluster[i])) return true;
  // More clusters than were kept: sent, but for the one case the header names.
  const int32_t last = reach.last_cluster;
  if (last <= 0) return false;
  for (int32_t c = reach.cluster[reach.clusters - 1]; c < last; c++)
    if (row_has(*sight.map, eye.cluster, c)) return true;
  return reach.cluster[reach.clusters - 1] > last || !row_has(*sight.map, eye.cluster, last);
}

int sight_show(const Sight& sight, const SightEye& eye, std::span<uint8_t> mask) {
  if (!sight.map) {
    if (!mask.empty()) mask[0] = 0;
    return 1;
  }
  const int bytes = std::min<int>((sight.areas + 7) >> 3, int(mask.size()));
  for (int a = 0; a < bytes * 8; a++) {
    const bool shown = eye.area < 0 || (a < sight.areas && sight_joined(sight, eye.area, a));
    if (shown) mask[size_t(a >> 3)] &= uint8_t(~(1u << (a & 7)));
  }
  return bytes;
}

}  // namespace ge::gen3
