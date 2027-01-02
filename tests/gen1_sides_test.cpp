// The side-of-a-line tests (kits/gen1/sides.hpp) where they part: on the line, where a fraction is
// lost in a product, and the slip sight makes on a level line.
//
// ge:summary Tests the side of a line as moves, shots and sight ask it, and where they differ
// ge:keywords test gen1 sides side-of-line left_of side_seen crossing box_crosses slip edge
// ge:skill gen1 testing
#include "check.hpp"
#include "gen1/sides.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;
using g1::Fixed;
using g1::from_units;
using g1::Ray;
using g1::Seen;

namespace {

Ray ray(int x, int y, int dx, int dy) {
  return {from_units(x), from_units(y), from_units(dx), from_units(dy)};
}

}  // namespace

TEST(left_is_left_whoever_asks) {
  for (const Ray& r : {ray(0, 0, 64, 32), ray(0, 0, 64, -32), ray(0, 0, 0, 64), ray(0, 0, 64, 0)}) {
    // A place well to the left: the ray turned a quarter and added to its middle.
    const Fixed mid_x{r.dx.raw / 2}, mid_y{r.dy.raw / 2};
    const Fixed left_x = mid_x - r.dy, left_y = mid_y + r.dx;
    const Fixed right_x = mid_x + r.dy, right_y = mid_y - r.dx;
    CHECK(g1::left_of(r, left_x, left_y) && !g1::left_of(r, right_x, right_y));
    CHECK(g1::left_of_by_signs(r, left_x, left_y) && !g1::left_of_by_signs(r, right_x, right_y));
    CHECK(g1::left_of_path(r, left_x, left_y) && !g1::left_of_path(r, right_x, right_y));
    CHECK(g1::side_seen(r, left_x, left_y) == Seen::left);
    CHECK(g1::side_seen(r, right_x, right_y) == Seen::right);
  }
}

TEST(a_place_on_the_line) {
  const Ray slant = ray(0, 0, 64, 32);
  CHECK(g1::left_of(slant, from_units(32), from_units(16)));
  CHECK(g1::left_of_path(slant, from_units(32), from_units(16)));
  CHECK(g1::side_seen(slant, from_units(32), from_units(16)) == Seen::on);
  // Just under a line that hardly climbs: the products lose the difference, and it counts as on.
  const Ray nearly = ray(0, 0, 1000, 1);
  CHECK(g1::left_of(nearly, {60000}, {0}) && !g1::left_of(nearly, from_units(2), {0}));
}

TEST(sight_takes_a_level_lines_height_for_a_place) {
  const Ray level = ray(0, 100, 64, 0);
  CHECK(g1::side_seen(level, from_units(100), from_units(300)) == Seen::on);  // its x is the y
  CHECK(g1::side_seen(level, from_units(101), from_units(300)) == Seen::left);
  CHECK(g1::side_seen(level, from_units(101), from_units(50)) == Seen::right);
}

TEST(where_two_lines_cross) {
  const Ray path = ray(0, 0, 100, 0);
  CHECK(g1::crossing_at(path, ray(25, -10, 0, 20)).raw == 1 << 14);
  CHECK(g1::crossing_at(path, ray(-50, -10, 0, 20)).raw == -(1 << 15));
  CHECK(g1::crossing_at(path, ray(0, 5, 10, 0)).raw == 0);  // the same way: never
}

TEST(a_square_that_touches_a_line_is_not_over_it) {
  g1::Map map = g1::sample_map();
  ge::sectors::finish_form(&map.form);
  const g1::Line& join = map.form.lines[6];  // x 256, y 0 to 256
  const auto over = [&](int left, int bottom, int right, int top) {
    return g1::box_crosses(
        map.form, join, {from_units(left), from_units(bottom), from_units(right), from_units(top)});
  };
  CHECK(over(250, 100, 260, 110));
  CHECK(!over(240, 100, 256, 110) && !over(256, 100, 270, 110));
  CHECK(!over(250, 256, 260, 270));  // past its end
}
