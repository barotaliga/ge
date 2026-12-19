// The kit's server sight (gen3/sight.hpp): with no map every eye sees everything and no area is
// hidden; on a map of this generation, areas join while a door between them is open, each
// opening counted, and an area's group joins through a third area.
//
// ge:summary Test: the server sight: no map sees all, areas joined by counted openings, groups
// ge:keywords test sight visibility area group door join area-bits
// ge:skill gen3 brush testing
#include <cstdint>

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

}  // namespace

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
