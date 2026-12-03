// WHAT AN EYE ON A QUAKE III ARENA MAP MAY BE SENT: the map's visibility between clusters, and its
// areas joined where a door between two of them stands open.
//
// - **Areas.** Every leaf names an area (below 0: none). The map lists no portals: an entity that
//   touches two areas (a door in its frame) joins them while the rules say it is open, and each
//   opening counts, so two doors between the same areas keep them joined until both shut
//   (`q3_sight_join`). Areas joined directly or through others are one GROUP. A map of another
//   family with no area data has one group.
// - **Where an entity is** (`q3_sight_reach`): the leaves its box touches give at most two areas
//   (the first found, and the last one that differs from it) and up to sixteen clusters. A box in
//   more leaves than that keeps the cluster of the last leaf found as well, and counts as seen
//   when any cluster numbered from its sixteenth up to, not including, that last one is seen.
//   A box that touches no leaf is nowhere and is never sent.
// - **What an eye sees** (`q3_sight_eye`): its leaf's area and cluster. An entity is seen when
//   one of its areas is in the eye's area's group and one of its clusters is in the eye's
//   cluster's row. An eye in no cluster sees nothing; an eye in no area is joined to nothing.
// - **The areas' bits a client is sent** mark what it must NOT draw: `q3_sight_show` clears the
//   bit of every area in the eye's group (all of them for an eye in no area) in a mask that
//   starts all set, so several eyes of one snapshot add up.
//
// With no map every eye sees every entity and every area.
//
// ge:summary Quake III Arena's visibility for a server: areas joined by open doors, an entity's
// ge:summary clusters and areas, what an eye sees, the areas' mask a client is sent
// ge:keywords q3 sight visibility pvs cluster area area-portal door flood group area-bits areamask
// ge:keywords q3_sight_start q3_sight_join q3_sight_reach q3_sight_eye q3_sight_sees q3_sight_show
// ge:skill net shooter brush
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/map.hpp"
#include "shooter/vec.hpp"

namespace shooters_edge::net {

constexpr int kQ3ReachClusters = 16;

struct Q3Sight {
  const ge::brush::Map* map = nullptr;  // none: everything is seen
  bool use_areas = false;
  int areas = 0;
  std::vector<int32_t> joins;  // areas x areas: how many open doors join the pair
  std::vector<int32_t> group;  // an area's group
};

// Where an entity's box lies.
struct Q3Reach {
  bool anywhere = false;
  int32_t area = -1, area2 = -1;
  int clusters = 0;
  int32_t cluster[kQ3ReachClusters] = {};
  int32_t last_cluster = 0;  // set when the box is in more clusters than are kept
};

struct Q3Eye {
  int32_t area = -1, cluster = -1;
};

// `map` may be null; it must outlive the sight. Every door starts shut.
void q3_sight_start(Q3Sight& sight, const ge::brush::Map* map);
// A door between `a` and `b` opened or shut. Nothing for an area below 0 or past the map's.
void q3_sight_join(Q3Sight& sight, int32_t a, int32_t b, bool open);
bool q3_sight_joined(const Q3Sight& sight, int32_t a, int32_t b);
Q3Reach q3_sight_reach(const Q3Sight& sight, ge::shooter::Vec3f lo, ge::shooter::Vec3f hi);
Q3Eye q3_sight_eye(const Q3Sight& sight, ge::shooter::Vec3f at);
bool q3_sight_sees(const Q3Sight& sight, const Q3Eye& eye, const Q3Reach& reach);
// Clears in `mask` the bit of each area `eye` may draw; the mask's bytes for this map (0 with
// no map: the client is sent one byte, nothing hidden).
int q3_sight_show(const Q3Sight& sight, const Q3Eye& eye, std::span<uint8_t> mask);

}  // namespace shooters_edge::net
