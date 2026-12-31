// What Return to Castle Wolfenstein's rules see from where (games/rtcw/server/rtcw_sight.hpp) on a
// map of three places: two parted by a door, and one the map itself hides from the first. The
// door's areas join while it is open and part when it shuts, wherever its leaf stands by then; a
// save's open doors join them again; with no map everything is seen.
//
// ge:summary Test: the rules' sight: hidden places, a door's areas joined and parted, a save
// ge:keywords test rtcw sight visibility area door open shut save
// ge:skill shooter testing
#include <cstdint>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_sight.hpp"

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

constexpr sh::Vec3f kHall{64, 0, 0}, kCellar{64, 256, 0}, kCell{-64, 0, 0};

// The hall and the cellar past y 128 in area 0, the cell below x 0 in area 1. Every place sees
// every other but the hall and the cellar.
br::Map three_places() {
  br::Map map;
  map.family = br::Family::v46;
  map.planes = {{{1, 0, 0}, 0, 0}, {{0, 1, 0}, 128, 1}};
  map.nodes = {{0, {1, -3}}, {1, {-2, -1}}};
  map.leaves.resize(3);
  for (int32_t n = 0; n < 3; ++n) map.leaves[size_t(n)].cluster = n;
  map.leaves[2].area = 1;
  map.clusters = 3;
  map.row_bytes = 1;
  map.pvs = {0b101, 0b110, 0b111};
  return map;
}

// A door's leaf in the gap at x 0.
sv::RtcwEnt door() {
  sv::RtcwEnt e;
  e.s.number = 70;
  e.r.absmin = {-4, -32, 0};
  e.r.absmax = {4, 32, 96};
  return e;
}

}  // namespace

TEST(with_no_map_everything_is_seen) {
  sv::RtcwSight sight;
  sv::rtcw_sight_start(sight, nullptr);
  sv::rtcw_sight_door(sight, door(), true);
  CHECK(sight.open.empty());
  CHECK(sv::rtcw_sees(sight, kHall, kCellar));
  CHECK(sv::rtcw_sees_box(sight, kHall, kCell, kCell));
}

TEST(a_shut_door_hides_what_the_map_would_show) {
  const br::Map map = three_places();
  sv::RtcwSight sight;
  sv::rtcw_sight_start(sight, &map);
  CHECK(sv::rtcw_sees(sight, kHall, kHall));
  CHECK(!sv::rtcw_sees(sight, kHall, kCellar));
  CHECK(!sv::rtcw_sees(sight, kHall, kCell));
  sv::RtcwEnt leaf = door();
  // The leaf itself lies in both places.
  CHECK(sv::rtcw_sees_box(sight, kHall, leaf.r.absmin, leaf.r.absmax));
  sv::rtcw_sight_door(sight, leaf, true);
  sv::rtcw_sight_door(sight, leaf, true);
  CHECK(sight.open.size() == 1);
  CHECK(sv::rtcw_sees(sight, kHall, kCell) && sv::rtcw_sees(sight, kCell, kHall));
  CHECK(!sv::rtcw_sees(sight, kHall, kCellar));
  // Swung wholly into the cell it still parts the two it opened.
  leaf.r.absmin.x = -64, leaf.r.absmax.x = -8;
  sv::rtcw_sight_door(sight, leaf, false);
  CHECK(sight.open.empty());
  CHECK(!sv::rtcw_sees(sight, kHall, kCell));
}

TEST(a_level_read_from_a_save_sees_through_its_open_doors) {
  const br::Map map = three_places();
  sv::RtcwSight before;
  sv::rtcw_sight_start(before, &map);
  sv::rtcw_sight_door(before, door(), true);
  sv::RtcwSight after;
  sv::rtcw_sight_start(after, &map);
  after.open = before.open;
  sv::rtcw_sight_rejoin(after);
  CHECK(sv::rtcw_sees(after, kHall, kCell));
  after.open.clear();
  sv::rtcw_sight_rejoin(after);
  CHECK(!sv::rtcw_sees(after, kHall, kCell));
}
