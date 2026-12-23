// WHAT AN EYE ON A MAP MAY BE SENT: the map's visibility between clusters, and its areas joined
// where a door between two of them stands open. Every game of this generation's server sends by it.
//
// - **Areas.** Every leaf names an area (below 0: none). The map lists no portals: an entity that
//   touches two areas (a door in its frame) joins them while the rules say it is open, and each
//   opening counts, so two doors between the same areas keep them joined until both shut
//   (`sight_join`). Areas joined directly or through others are one GROUP. A map of another
//   family with no area data has one group.
// - **Where an entity is** (`sight_reach`): the leaves its box touches give at most two areas
//   (the first found, and the last one that differs from it) and up to sixteen clusters. A box
//   that fills all sixteen also keeps the cluster of the last leaf it touches that lies in one.
//   Such a large thing is sent even to an eye that sees none of the sixteen: nobody knows what
//   else it touches, so it is better sent than missing. An original server leaves it out in one
//   case, and so does this one: counting the cluster numbers up from the sixteenth, the first the
//   eye sees is the last leaf's own (or that number is 0).
//   A box that touches no leaf is nowhere and is never sent.
// - **What an eye sees** (`sight_eye`): its leaf's area and cluster. An entity is seen when
//   one of its areas is in the eye's area's group and one of its clusters is in the eye's
//   cluster's row (or it is too large to tell, above). An eye in no cluster sees nothing; an eye in
//   no area is joined to nothing.
// - **The areas' bits a client is sent** mark what it must NOT draw: `sight_show` clears the
//   bit of every area in the eye's group (all of them for an eye in no area) in a mask that
//   starts all set, so several eyes of one snapshot add up.
//
// With no map every eye sees every entity and every area.
//
// ge:summary A server's visibility: areas joined by open doors, an entity's clusters and areas,
// ge:summary what an eye sees, the areas' mask a client is sent
// ge:keywords sight visibility pvs cluster area area-portal door flood group area-bits areamask
// ge:keywords sight_start sight_join sight_reach sight_eye sight_sees sight_show
// ge:skill gen3 net brush
// ge:test tests/gen3_sight_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/map.hpp"
#include "shooter/vec.hpp"

namespace ge::gen3 {

constexpr int kSightClusters = 16;

struct Sight {
  const ge::brush::Map* map = nullptr;  // none: everything is seen
  bool use_areas = false;
  int areas = 0;
  std::vector<int32_t> joins;  // areas x areas: how many open doors join the pair
  std::vector<int32_t> group;  // an area's group
};

// Where an entity's box lies.
struct SightReach {
  bool anywhere = false;
  int32_t area = -1, area2 = -1;
  int clusters = 0;
  int32_t cluster[kSightClusters] = {};
  int32_t last_cluster = 0;  // set when the box fills every kept one
};

struct SightEye {
  int32_t area = -1, cluster = -1;
};

// `map` may be null; it must outlive the sight. Every door starts shut.
void sight_start(Sight& sight, const ge::brush::Map* map);
// A door between `a` and `b` opened or shut. Nothing for an area below 0 or past the map's.
void sight_join(Sight& sight, int32_t a, int32_t b, bool open);
bool sight_joined(const Sight& sight, int32_t a, int32_t b);
SightReach sight_reach(const Sight& sight, ge::shooter::Vec3f lo, ge::shooter::Vec3f hi);
SightEye sight_eye(const Sight& sight, ge::shooter::Vec3f at);
bool sight_sees(const Sight& sight, const SightEye& eye, const SightReach& reach);
// Clears in `mask` the bit of each area `eye` may draw; the mask's bytes for this map (0 with
// no map: the client is sent one byte, nothing hidden).
int sight_show(const Sight& sight, const SightEye& eye, std::span<uint8_t> mask);

}  // namespace ge::gen3
