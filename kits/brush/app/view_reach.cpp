// The leaves a view sees and how far off the farthest lies (view_reach.hpp).
//
// ge:summary A view's leaves by visibility, area and edges, and the box round them measured
// ge:keywords view_reach leaf_in_view visible-bounds pvs areas edges
// ge:skill brush render
// ge:test tests/brush_view_reach_test.cpp
#include "brush/app/view_reach.hpp"

#include <algorithm>
#include <cmath>

namespace ge::brush::app {

bool leaf_in_view(const LeafView& view, const Leaf& leaf) {
  const Map& map = *view.map;
  if (!view.whole) {
    const int32_t from = view.leaf < map.leaves.size() ? map.leaves[view.leaf].cluster : -1;
    const bool every_leaf = from < 0 || map.pvs.empty();
    if (!every_leaf && !cluster_sees(map, from, leaf.cluster)) return false;
    if (!view.areas.empty()) {
      const auto area = size_t(leaf.area);
      const bool open = leaf.area >= 0 && area / 8 < view.areas.size() &&
                        ((view.areas[area / 8] >> (area % 8)) & 1) != 0;
      if (leaf.solid || !open) return false;
    }
  }
  // Its box wholly behind one of the picture's edges: the corner farthest along the edge's
  // normal is still behind it.
  for (const auto& edge : view.edges) {
    float far = 0;
    for (int k = 0; k < 3; ++k) far += edge[k] * (edge[k] >= 0 ? leaf.maxs[k] : leaf.mins[k]);
    if (far < edge[3]) return false;
  }
  return true;
}

float view_reach(const LeafView& view) {
  float lo[3] = {}, hi[3] = {};
  bool any = false;
  for (const Leaf& leaf : view.map->leaves) {
    if (leaf.solid || !leaf_in_view(view, leaf)) continue;
    for (int k = 0; k < 3; ++k) {
      lo[k] = any ? std::min(lo[k], leaf.mins[k]) : leaf.mins[k];
      hi[k] = any ? std::max(hi[k], leaf.maxs[k]) : leaf.maxs[k];
    }
    any = true;
  }
  if (!any) return 0;
  float squares = 0;
  for (int k = 0; k < 3; ++k) {
    const float away = std::max(std::fabs(lo[k] - view.eye[k]), std::fabs(hi[k] - view.eye[k]));
    squares += away * away;
  }
  return std::sqrt(squares);
}

}  // namespace ge::brush::app
