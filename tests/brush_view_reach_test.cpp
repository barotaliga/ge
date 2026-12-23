// kits/brush/app/view_reach.hpp: which leaves of a map a view sees and how far off the farthest
// lies, on a row of four hand-made rooms; and where a cloud layer hangs by it.
//
// ge:summary Test: a view's leaves by visibility, areas and edges, and its reach
// ge:keywords test brush view-reach view_reach leaf_in_view cloud_distance pvs areas
// ge:skill brush testing
#include <algorithm>
#include <cmath>

#include "brush/app/material_light.hpp"
#include "brush/app/view_reach.hpp"
#include "brush/map.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

// Rooms 100 units long in a row along x, each a cluster and an area of its own, seen from the
// first; the solid between nothing (its box far out) is the last leaf.
br::Map row_of_rooms() {
  br::Map m;
  m.family = br::Family::v46;
  for (int i = 0; i < 4; ++i) {
    br::Leaf room;
    room.cluster = room.area = i;
    room.mins[0] = float(i) * 100, room.maxs[0] = float(i) * 100 + 100;
    room.mins[1] = -50, room.maxs[1] = 50, room.maxs[2] = 80;
    m.leaves.push_back(room);
  }
  br::Leaf rock;
  rock.solid = true;
  std::fill_n(rock.maxs, 3, 9000.0f);
  m.leaves.push_back(rock);
  m.clusters = 4;
  m.row_bytes = 1;
  m.pvs = {0b0111, 0b0111, 0b1111, 0b1100};  // the first room sees the first three
  return m;
}

ba::LeafView from_the_first(const br::Map& m) {
  ba::LeafView v;
  v.map = &m;
  v.eye[0] = 50, v.eye[2] = 40;
  return v;
}

bool near(double a, double b) { return std::abs(a - b) < 1e-3; }
double corner(double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); }

TEST(a_views_reach_is_the_farthest_corner_of_the_rooms_it_sees) {
  const br::Map m = row_of_rooms();
  ba::LeafView v = from_the_first(m);
  CHECK(near(ba::view_reach(v), corner(250, 50, 40)));
  v.whole = true;  // every room, the rock never
  CHECK(near(ba::view_reach(v), corner(350, 50, 40)));
  v.whole = false;
  v.leaf = 4;  // stood in the rock: every room
  CHECK(near(ba::view_reach(v), corner(350, 50, 40)));
  CHECK(near(ba::cloud_distance(350), 200));
}

TEST(a_shut_area_and_the_pictures_edges_shorten_it) {
  const br::Map m = row_of_rooms();
  ba::LeafView v = from_the_first(m);
  const uint8_t shut[1] = {0b1011};  // the third room's door is shut
  v.areas = shut;
  CHECK(near(ba::view_reach(v), corner(150, 50, 40)));
  v.areas = {};
  ba::SceneEye eye;  // looking back along -x: only the room it stands in
  std::copy_n(v.eye, 3, eye.at);
  eye.ahead[0] = -1, eye.left[1] = -1;
  ba::view_edges(eye, 90, 90, v.edges);
  CHECK(near(ba::view_reach(v), corner(50, 50, 40)));
  const uint8_t none[1] = {0};
  v.areas = none;
  CHECK(ba::view_reach(v) == 0);
}

TEST(the_kept_leaves_reach_as_far_as_asking_every_leaf) {
  const br::Map m = row_of_rooms();
  ba::LeafView v = from_the_first(m);
  ba::SceneEye eye;
  std::copy_n(v.eye, 3, eye.at);
  std::vector<uint32_t> kept;
  const uint8_t shut[1] = {0b1011};
  for (const bool door : {false, true}) {
    v.areas = door ? std::span<const uint8_t>(shut) : std::span<const uint8_t>();
    for (v.leaf = 0; v.leaf < m.leaves.size(); ++v.leaf) {
      for (const float way : {1.0f, -1.0f}) {
        eye.ahead[0] = way, eye.left[1] = way;
        ba::view_edges(eye, 90, 90, v.edges);
        ba::leaves_in_sight(v, &kept);
        v.among = {};
        const float asked = ba::view_reach(v);
        v.among = kept;
        CHECK_BITS(ba::view_reach(v), asked);
      }
    }
  }
}

}  // namespace
