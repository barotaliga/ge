// kits/brush/app/face_reach.hpp: which faces the sky may light, off the map's visibility (a room
// that sees no sky is out, a room under water and a face no leaf marks are in, a map without a sky
// has none and one without visibility all), and whether a light's sphere meets a face's box and
// plane.
//
// ge:summary Tests for which light can reach a face: the sky by the visibility, a light by its box
// ge:keywords test brush face reach faces_seeing_sky light_reaches_face face-class
// ge:skill brush testing
#include <cstdint>
#include <vector>

#include "brush/app/face_reach.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

br::Leaf leaf(int32_t cluster, int32_t contents, uint32_t first, uint32_t marks) {
  br::Leaf l;
  l.cluster = cluster;
  l.contents = contents;
  l.first_mark = first;
  l.marks = marks;
  return l;
}

// Four rooms in a row, each a cluster with a face of its own (0 to 3): the yard (0) with the sky
// (face 4), the hall (1) that sees it, the cellar (2) that sees only the hall, and a pool (3) that
// sees nothing but itself. Face 5 is a door's: no leaf marks it.
br::Map rooms() {
  br::Map m;
  m.family = br::Family::v29;
  m.surfaces.resize(6);
  m.clusters = 4;
  m.row_bytes = 1;
  m.pvs = {0b0011, 0b0111, 0b0110, 0b1000};
  m.marks = {0, 4, 1, 2, 3};
  m.leaves = {leaf(-1, -2, 0, 0), leaf(0, -1, 0, 2), leaf(1, -1, 2, 1), leaf(2, -1, 3, 1),
              leaf(3, -3, 4, 1)};
  return m;
}

}  // namespace

TEST(the_sky_may_light_what_sees_it) {
  const br::Map m = rooms();
  const std::vector<uint8_t> sky = {0, 0, 0, 0, 1, 0};
  const std::vector<uint8_t> want = {1, 1, 0, 1, 1, 1};
  CHECK(ba::faces_seeing_sky(m, sky) == want);
}

TEST(no_sky_lights_nothing_and_no_visibility_hides_nothing) {
  br::Map m = rooms();
  CHECK(ba::faces_seeing_sky(m, std::vector<uint8_t>(6, 0)) == std::vector<uint8_t>(6, 0));
  m.pvs.clear();
  CHECK(ba::faces_seeing_sky(m, std::vector<uint8_t>{0, 0, 0, 0, 1, 0}) ==
        std::vector<uint8_t>(6, 1));
}

TEST(a_light_reaches_a_face_by_its_box_and_its_plane) {
  const float lo[3] = {0, 0, 0}, hi[3] = {4, 0, 4};
  const float floor[4] = {0, 1, 0, 0};
  const float over[3] = {2, 3, 2}, beside[3] = {7, 0, 2}, corner[3] = {7, 0, 8};
  CHECK(ba::light_reaches_face(over, 3.5f, lo, hi, floor));
  CHECK(!ba::light_reaches_face(over, 2.5f, lo, hi, floor));
  const float under[3] = {2, -1, 2}, on[3] = {2, -0.05f, 2};
  CHECK(!ba::light_reaches_face(under, 3.5f, lo, hi, floor));
  CHECK(ba::light_reaches_face(under, 3.5f, lo, hi, nullptr));
  CHECK(ba::light_reaches_face(on, 3.5f, lo, hi, floor));
  CHECK(ba::light_reaches_face(beside, 3.5f, lo, hi, nullptr));
  CHECK(!ba::light_reaches_face(corner, 4.5f, lo, hi, nullptr));  // 5 m from the corner
  // A slope's box holds the light, its plane passes further off than the reach.
  const float slo[3] = {0, 0, 0}, shi[3] = {10, 10, 0};
  const float slope[4] = {0.70710678f, 0.70710678f, 0, -7.0710678f};
  const float inside[3] = {1, 1, 0};
  CHECK(ba::light_reaches_face(inside, 2, slo, shi, nullptr));
  CHECK(!ba::light_reaches_face(inside, 2, slo, shi, slope));
  const float away[4] = {-0.70710678f, -0.70710678f, 0, 7.0710678f};  // the slope's other side
  CHECK(!ba::light_reaches_face(inside, 2, slo, shi, away));
}

TEST(a_box_past_a_side_of_the_view_is_not_on_screen) {
  // An eye at (10, 0, 0) looking along +z through a square lens a quarter turn wide.
  const float r = 0.70710678f;
  const float planes[5][4] = {
      {r, 0, r, 0}, {-r, 0, r, 0}, {0, r, r, 0}, {0, -r, r, 0}, {0, 0, 1, -0.1f}};
  const double eye[3] = {10, 0, 0};
  const auto shown = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    return ba::box_may_show(planes, eye, lo, hi);
  };
  CHECK(shown(9, -1, 5, 11, 1, 6));
  CHECK(!shown(9, -1, -6, 11, 1, -5));      // behind
  CHECK(!shown(-20, -1, 5, -10, 1, 6));     // past the left side
  CHECK(shown(-20, -1, 5, 6, 1, 6));        // across it
  CHECK(!shown(9, 20, 5, 11, 21, 6));       // over the top
  CHECK(shown(-90, -90, -90, 90, 90, 90));  // round the eye
  CHECK(shown(16.01f, -1, 5, 17, 1, 6));    // a hair past the side: within the slack
}
