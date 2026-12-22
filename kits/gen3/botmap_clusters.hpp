// A BOT MAP'S ROUTING CLUSTERS: a built bot map (botmap_ways.hpp) cut into clusters at its
// doorways, so a route is worked out inside a cluster and between the doorways, never over the
// whole map at once.
//
// - **Doorways**: a grounded area (with any area beside it that fits fewer of the bodies, a
//   ducked-only slot under its lintel) whose open sides lie on two planes only, the floors beyond
//   each plane joined to one another, and no edge shared by the two sides: a slab between two
//   rooms. Each becomes a portal.
// - **Clusters**: the areas that are not doorways, joined by an open face or a way (either
//   direction). A doorway that does not part exactly two clusters, or that touches a doorway
//   parting another pair, is given back to its rooms (the lowest first, one at a time), and the
//   clusters are found again, until every doorway parts two. Then any area whose loss splits the
//   map (a corridor's link) is tried too, and a doorway the routing's tables gain nothing from
//   (two clusters joined cost less than its portal) is given back the same way.
// - **Numbers**: clusters by their lowest area, portals by their area; inside a cluster the areas
//   with ways first, then its portals with ways, then the rest, as the routing's tables want.
//
// ge:summary A built bot map's routing clusters and portals, found at its doorways
// ge:keywords bot-map aas-build botmap clusters portals doorways routing botmap_clusters
// ge:keywords m83c
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <cstdint>

#include "brush/compile/tree.hpp"
#include "gen3/aas.hpp"

namespace ge::gen3 {

// What clustering made: the doorways found, those given back, and what is left.
struct BotClusters {
  int32_t doorways = 0, given_back = 0;  // portal areas found; found but not parting two
  int32_t clusters = 0, portals = 0;     // as stored (no dummies counted)
  int32_t way_areas = 0, largest = 0;    // areas with a way out; the most in one cluster
  int64_t cost = 0;                      // the routing's tables' size: lower is better
};

// The clusters and portals of `aas` (areas and ways built), stored in it.
// False when `onward` gave it up.
bool botmap_clusters(Aas& aas, BotClusters& out, const ge::brush::mapc::Onward& onward = {});

// The routing's tables' size for `aas`'s clusters: each cluster's way areas squared, and every
// way area once per portal (what the shipped bot maps are set against).
int64_t botmap_cluster_cost(const Aas& aas);

}  // namespace ge::gen3
