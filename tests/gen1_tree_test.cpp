// The walk down a map's tree (kits/gen1/tree.hpp) and the side a place is on when it lies on a cut.
//
// ge:summary Tests the side-of-a-cut test at its edges and the room a place is in
// ge:keywords test gen1 tree side-of-cut room-at on-the-line
// ge:skill gen1 determinism testing
#include "check.hpp"
#include "gen1/tree.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;
using g1::from_units;

namespace {

g1::Branch cut(int x, int y, int dx, int dy) {
  g1::Branch b;
  b.x = from_units(x);
  b.y = from_units(y);
  b.dx = from_units(dx);
  b.dy = from_units(dy);
  return b;
}
bool left(const g1::Branch& b, int x, int y) {
  return g1::left_of_cut(b, from_units(x), from_units(y));
}

}  // namespace

TEST(a_place_on_a_cut) {
  // North, south, east, west: the left hand of each, and the line itself.
  CHECK(left(cut(0, 0, 0, 8), -1, 0) && !left(cut(0, 0, 0, 8), 1, 0));
  CHECK(left(cut(0, 0, 0, 8), 0, 3) && !left(cut(0, 0, 0, -8), 0, 3));
  CHECK(left(cut(0, 0, 8, 0), 0, 1) && !left(cut(0, 0, 8, 0), 0, -1));
  CHECK(!left(cut(0, 0, 8, 0), 3, 0) && left(cut(0, 0, -8, 0), 3, 0));
  // Slanting: the line itself is on the left, whichever way it runs.
  CHECK(left(cut(0, 0, 8, 8), 0, 4) && !left(cut(0, 0, 8, 8), 4, 0));
  CHECK(left(cut(0, 0, 8, 8), 4, 4) && left(cut(0, 0, -8, -8), 4, 4));
  // The signs alone answer here.
  CHECK(left(cut(0, 0, 8, 8), -4, 4) && !left(cut(0, 0, 8, 8), 4, -4));
  CHECK(!left(cut(0, 0, -8, -8), -4, 4) && left(cut(0, 0, -8, -8), 4, -4));
}

TEST(the_room_a_place_is_in) {
  g1::Map map = g1::sample_map();
  CHECK(g1::room_at(map, from_units(64), from_units(64)) == 0);
  CHECK(g1::room_at(map, from_units(300), from_units(64)) == 1);
  CHECK(g1::room_at(map, from_units(256), from_units(64)) == 0);
  map.branches.clear();
  CHECK(g1::leaf_at(map, from_units(300), {}) == 0);
}
