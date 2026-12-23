// The kit's server sight (gen3/sight.hpp): with no map every eye sees everything and no area is
// hidden; on a map of this generation, areas join while a door between them is open, each
// opening counted, and an area's group joins through a third area; a thing in more clusters than
// are kept one by one is sent though none of them is seen.
//
// ge:summary Test: the server sight: no map sees all, areas joined by counted openings, groups,
// ge:summary large things, a box that touches a plane
// ge:keywords test sight visibility area group door join area-bits large-entity overflow
// ge:skill gen3 brush testing
#include <cstdint>
#include <initializer_list>

#include "brush/map.hpp"
#include "check.hpp"
#include "gen3/sight.hpp"

namespace gn = ge::gen3;
namespace br = ge::brush;

namespace {

// A map of this generation whose leaves name areas 0, 1 and 2 (no visibility rows: only the
// areas are asked).
br::Map three_areas() {
  br::Map map;
  map.family = br::Family::v46;
  for (int32_t area : {0, 1, 2}) {
    br::Leaf leaf;
    leaf.area = area;
    map.leaves.push_back(leaf);
  }
  return map;
}

// A row of `rooms` slabs along x, 32 units each from 0 up, each its own cluster by its number,
// then one slab of solid. The eye's cluster 0 sees only the clusters in `seen`.
br::Map row_of_rooms(int rooms, std::initializer_list<int> seen) {
  br::Map map;
  map.family = br::Family::v46;
  map.clusters = rooms;
  map.row_bytes = uint32_t(rooms + 7) / 8;
  map.pvs.assign(size_t(rooms) * map.row_bytes, 0);
  for (int c : seen) map.pvs[size_t(c >> 3)] |= uint8_t(1u << (c & 7));
  for (int i = 0; i < rooms; i++) {
    // The plane faces -x, so the lower room is in front and is found first.
    br::Plane plane;
    plane.n[0] = -1;
    plane.d = -32.0f * float(i + 1);
    map.planes.push_back(plane);
    br::Node node;
    node.plane = uint32_t(i);
    node.child[0] = -1 - i;
    node.child[1] = i + 1 < rooms ? i + 1 : -1 - rooms;
    map.nodes.push_back(node);
  }
  for (int i = 0; i <= rooms; i++) {
    br::Leaf leaf;
    leaf.solid = i == rooms;
    leaf.cluster = leaf.solid ? -1 : i;
    leaf.area = leaf.solid ? -1 : 0;
    map.leaves.push_back(leaf);
  }
  return map;
}

// Whether the eye in room 0 is sent a box from room `first` to the end of room `last`.
bool sent(const br::Map& map, int first, int last) {
  gn::Sight sight;
  gn::sight_start(sight, &map);
  gn::SightEye eye;
  eye.area = eye.cluster = 0;
  const float lo = 32.0f * float(first) + 8, hi = 32.0f * float(last) + 24;
  return gn::sight_sees(sight, eye, gn::sight_reach(sight, {lo, 0, 0}, {hi, 8, 8}));
}

}  // namespace

TEST(a_thing_in_more_clusters_than_are_kept_is_sent_unless_the_last_alone_is_seen) {
  // Fifteen clusters are all kept: sent only when one is seen.
  CHECK(!sent(row_of_rooms(40, {0}), 1, 15));
  CHECK(sent(row_of_rooms(40, {0, 15}), 1, 15));
  // Sixteen and more: sent though none is seen.
  CHECK(sent(row_of_rooms(40, {0}), 1, 16));
  CHECK(sent(row_of_rooms(40, {0}), 1, 30));
  CHECK(sent(row_of_rooms(40, {0, 20}), 1, 30));
  // The one case it is not: from the sixteenth up, the last leaf's cluster is the first seen.
  CHECK(!sent(row_of_rooms(40, {0, 30}), 1, 30));
  CHECK(sent(row_of_rooms(40, {0, 20, 30}), 1, 30));
}

TEST(a_large_things_last_leaf_may_be_solid_or_past_the_listed_ones) {
  CHECK(sent(row_of_rooms(40, {0}), 1, 40));       // ends in the solid slab
  CHECK(!sent(row_of_rooms(40, {0, 39}), 1, 40));  // its last cluster is still room 39's
  CHECK(sent(row_of_rooms(200, {0}), 1, 180));
  CHECK(!sent(row_of_rooms(200, {0, 180}), 1, 180));
}

TEST(a_box_that_only_touches_a_plane_lies_behind_it) {
  br::Map map = row_of_rooms(1, {0});
  map.planes[0].n[0] = 1;  // now the slab from 32 up is in front, room 0's, and solid behind it
  map.planes[0].d = 32;
  map.planes[0].type = 0;
  gn::Sight sight;
  gn::sight_start(sight, &map);
  CHECK(gn::sight_reach(sight, {8, 0, 0}, {32, 8, 8}).clusters == 0);
  CHECK(gn::sight_reach(sight, {8, 0, 0}, {33, 8, 8}).clusters == 1);
  CHECK(gn::sight_reach(sight, {32, 0, 0}, {40, 8, 8}).clusters == 1);
}

TEST(no_map_sees_everything_and_hides_no_area) {
  gn::Sight sight;
  gn::sight_start(sight, nullptr);
  const gn::SightReach reach = gn::sight_reach(sight, {0, 0, 0}, {1, 1, 1});
  CHECK(reach.anywhere);
  CHECK(gn::sight_sees(sight, gn::sight_eye(sight, {5, 5, 5}), reach));
  uint8_t mask[4] = {0xff, 0xff, 0xff, 0xff};
  CHECK(gn::sight_show(sight, {}, mask) == 1);
  CHECK(mask[0] == 0);
}

TEST(areas_join_while_any_door_between_them_is_open) {
  const br::Map map = three_areas();
  gn::Sight sight;
  gn::sight_start(sight, &map);
  CHECK(sight.areas == 3);
  CHECK(!gn::sight_joined(sight, 0, 1));
  gn::sight_join(sight, 0, 1, true);
  gn::sight_join(sight, 0, 1, true);
  gn::sight_join(sight, 0, 1, false);
  CHECK(gn::sight_joined(sight, 0, 1));  // one of the two doors still open
  gn::sight_join(sight, 0, 1, false);
  CHECK(!gn::sight_joined(sight, 0, 1));
}

TEST(an_area_joins_another_through_a_third) {
  const br::Map map = three_areas();
  gn::Sight sight;
  gn::sight_start(sight, &map);
  gn::sight_join(sight, 0, 1, true);
  gn::sight_join(sight, 1, 2, true);
  CHECK(gn::sight_joined(sight, 0, 2));
  uint8_t mask[1] = {0xff};
  gn::SightEye eye;
  eye.area = 2;
  CHECK(gn::sight_show(sight, eye, mask) == 1);
  CHECK(mask[0] == 0xf8);  // areas 0, 1 and 2 may be drawn; the rest of the byte stays hidden
}
