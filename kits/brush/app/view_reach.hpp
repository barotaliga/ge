// WHICH OF A MAP'S LEAVES A VIEW SEES, AND HOW FAR OFF THE FARTHEST LIES: what a view's moving
// lights are walked by (material_light.hpp) and what its clouds are hung by.
//
// - **In the view** (`leaf_in_view`): the leaf's cluster is seen from where the view stands (every
//   leaf, for an eye in no cluster or a map with no visibility), its area is open, and its box is
//   not wholly past one of the picture's four edges.
// - **The view's reach** (`view_reach`): the farthest corner, from the eye, of the one box round
//   every such leaf. It is short in a room and long over a valley, and it moves as the eye turns.
// - **The clouds** hang on a cube round the eye whose half side is the reach over `kSkyInside`, so
//   the cube's own corners lie within the reach (`cloud_distance`). Two things read how far that
//   is: air laid over the sky (distance_fog.hpp's `FrameFog::air_over_sky`), and a cloud layer
//   that ripples, whose wave goes by the place in the map of the cube's points.
//
// ge:summary The leaves a view of a map sees, how far off the farthest lies, where clouds hang
// ge:keywords view-reach view_reach leaf_in_view leaf-view cloud-distance cloud_distance far-plane
// ge:keywords visible-bounds cloud ripple turbulence sky fog pvs areas frustum
// ge:skill brush render
// ge:test tests/brush_view_reach_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush::app {

// One view of a frame, as the map's leaves are asked about it.
struct LeafView {
  const Map* map = nullptr;
  uint32_t leaf = 0;               // where the view sees the map from
  std::span<const uint8_t> areas;  // as `potentially_visible` takes them
  bool whole = false;              // every leaf is in the view, but for the edges
  float eye[3] = {};
  // The picture's four edges through the eye (material_light.hpp's `view_edges`): a point is
  // inside edge e when its dot with edges[e], less edges[e][3], is over 0. Zero: no edge.
  float edges[4][4] = {};
  // The leaves the view sees but for the edges (`leaves_in_sight`), when the caller kept them;
  // empty: every leaf of the map is asked.
  std::span<const uint32_t> among;
};

bool leaf_in_view(const LeafView& view, const Leaf& leaf);

// The numbers of the leaves that are not solid and in the view whatever its edges: the same for as
// long as the view stands in one leaf and no area opens or shuts.
void leaves_in_sight(LeafView view, std::vector<uint32_t>* out);

// Map units from the eye to the farthest corner of the box round every leaf in the view; 0 when
// it sees none.
float view_reach(const LeafView& view);

// A sky's cube round the eye: its half side this many times less than how far the view reaches.
inline constexpr float kSkyInside = 1.75f;
constexpr float cloud_distance(float reach) { return reach / kSkyInside; }

}  // namespace ge::brush::app
