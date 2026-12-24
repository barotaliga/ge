// kits/brush/sky_screen.hpp over written brush worlds: a yard walled by a sky on one side, a room
// beyond it. A thing in the room is hidden by the sky; one in the yard is not, nor one behind a
// plain wall (the wall hides it, not the sky), nor one that shows a corner past the sky's edge;
// a map with no sky has no screen.
//
// ge:summary Test: a thing wholly behind a sky face is told from one in sight or behind a wall
// ge:keywords test brush sky-screen hides hides_air fog behind-the-sky corner wall
// ge:skill brush testing
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/sky_screen.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1, bool sky) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  br::WorldBrush b = br::box_brush(lo, hi, 1, sky ? "world/sky" : "world/wall");
  for (br::WorldSide& s : b.sides) s.flags = sky ? 0x4 : 0;
  return b;
}

// A floor, and at x 256 a wall across the way: the sky from y 0 up to 512, plain below y 0, nothing
// past 512.
br::Map yard(bool sky, br::Family family) {
  br::BrushWorld w;
  w.models.resize(1);
  w.models[0] = {box(-512, -512, -16, 1024, 1024, 0, false), box(256, 0, 0, 272, 512, 512, sky),
                 box(256, -512, 0, 272, 0, 512, false)};
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error, family), error);
  br::Map m;
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  return m;
}

bool hides(br::SkyScreen& s, float x, float y, float z) {
  const float eye[3] = {0, 256, 64};
  const float lo[3] = {x - 16, y - 16, z - 16}, hi[3] = {x + 16, y + 16, z + 16};
  return s.hides(eye, lo, hi);
}

}  // namespace

TEST(a_thing_beyond_the_sky_is_hidden_and_no_other) {
  for (const br::Family family : {br::Family::v38, br::Family::v46}) {
    const br::Map m = yard(true, family);
    br::SkyScreen s(m);
    CHECK(s.any());
    CHECK(hides(s, 600, 256, 40));    // in the room beyond
    CHECK(!hides(s, 200, 256, 40));   // in the yard, before the sky
    CHECK(!hides(s, 600, -500, 40));  // behind the plain wall
    CHECK(!hides(s, 272, 530, 40));   // past the sky's edge, in sight
    // Its middle behind the sky, a side behind the plain wall: no part of it in sight.
    CHECK(hides(s, 600, -320, 40));
  }
}

TEST(a_fog_beyond_the_sky_is_hidden_until_a_part_of_it_is_in_sight) {
  const br::Map m = yard(true, br::Family::v46);
  br::SkyScreen s(m);
  const float eye[3] = {0, 256, 64};
  const float room_lo[3] = {400, 0, 0}, room_hi[3] = {900, 512, 100};
  CHECK(s.hides_air(eye, room_lo, room_hi));
  // One that reaches past the sky's edge, one the eye stands in, one the plain wall hides.
  const float wide_hi[3] = {900, 1000, 100};
  CHECK(!s.hides_air(eye, room_lo, wide_hi));
  const float yard_lo[3] = {-100, 0, 0};
  CHECK(!s.hides_air(eye, yard_lo, room_hi));
  const float walled_lo[3] = {400, -500, 0}, walled_hi[3] = {600, -300, 100};
  CHECK(!s.hides_air(eye, walled_lo, walled_hi));
}

TEST(a_map_with_no_sky_has_no_screen) {
  const br::Map m = yard(false, br::Family::v38);
  br::SkyScreen s(m);
  CHECK(!s.any());
  CHECK(!hides(s, 600, 256, 40));
}
