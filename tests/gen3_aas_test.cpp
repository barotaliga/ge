// The kit's bot map (gen3/aas.hpp, aas_sample.hpp, aas_route.hpp) on its own: two areas side by
// side, written and read back the same, a point's area by the side of the wall, the standard body's
// box when a bot map names none, the route across with the bit each kind of way needs, and the
// run speed a jump needs under the body's movement numbers.
//
// ge:summary Test: the kit's bot map alone: written and read back, a point's area, a route across
// ge:keywords test aas bot-map aas_read aas_bytes aas_area_at aas_route tfl presence-box
// ge:keywords aas-version-8 steepness aas_marks do-not-enter-large
// ge:skill gen3 bots testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_move.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/aas_sample.hpp"
#include "gen3/angles.hpp"

namespace gn = ge::gen3;

namespace {

// Area 1 on the -x side of x = 0, area 2 on the +x side, a walk from each into the other.
gn::Aas two_rooms() {
  gn::Aas a;
  a.map_checksum = 77;
  a.corners = {{0, 0, 0}, {0, -64, 0}, {0, 64, 0}};
  a.planes = {{{1, 0, 0}, 0, 0}, {{-1, 0, 0}, 0, 0}};
  a.edges = {{{0, 0}}, {{1, 2}}};
  a.edge_index = {1};
  a.faces = {{}, {0, 0, 1, 0, 2, 1}};
  a.face_index = {1, -1};
  a.areas = {{},
             {1, 1, 1, {-128, -64, 0}, {0, 64, 64}, {-64, 0, 0}},
             {2, 1, 0, {0, -64, 0}, {128, 64, 64}, {64, 0, 0}}};
  a.settings = {{},
                {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 0, 1, 1},
                {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 1, 1, 2}};
  const auto walk = static_cast<int32_t>(gn::Travel::walk);
  a.ways = {
      {}, {2, 1, 1, {-1, 0, 0}, {1, 0, 0}, walk, 20}, {1, -1, 1, {1, 0, 0}, {-1, 0, 0}, walk, 20}};
  a.nodes = {{}, {0, {-2, -1}}};
  a.clusters = {{}, {2, 2, 0, 0}};
  return a;
}

}  // namespace

TEST(a_bot_map_reads_back_what_was_written) {
  const std::vector<uint8_t> bytes = gn::aas_bytes(two_rooms());
  gn::Aas read;
  std::string error;
  CHECK_MSG(gn::aas_read(bytes, read, error), error);
  CHECK(read.map_checksum == 77);
  CHECK(gn::travel_of(read.ways[1]) == gn::Travel::walk);
  CHECK(gn::aas_bytes(read) == bytes);
  CHECK(gn::aas_area_at(read, {-40, 0, 16}) == 1);
  CHECK(gn::aas_area_at(read, {40, 0, 16}) == 2);
}

TEST(a_version_8_bot_map_keeps_each_area_s_steepness) {
  gn::Aas a = two_rooms();
  a.version = 8;
  a.settings[1].steepness = 0.25f;
  const std::vector<uint8_t> bytes = gn::aas_bytes(a);
  CHECK(bytes.size() ==
        gn::aas_bytes(two_rooms()).size() + size_t{12});  // four more bytes an area, three areas
  gn::Aas read;
  std::string error;
  CHECK_MSG(gn::aas_read(bytes, read, error), error);
  CHECK(read.version == 8);
  CHECK(read.settings[1].steepness == 0.25f && read.settings[2].steepness == 0);
  CHECK(gn::aas_bytes(read) == bytes);
  // Version 5 keeps none: written as 5, the steepness is gone.
  read.version = 5;
  gn::Aas five;
  CHECK_MSG(gn::aas_read(gn::aas_bytes(read), five, error), error);
  CHECK(five.version == 5 && five.settings[1].steepness == 0);
}

TEST(a_version_8_run_across_an_area_costs_more_on_steep_ground_and_rounds_up) {
  gn::Aas a = two_rooms();
  // Version 5: a third of 50 units (16.5), the fraction dropped; version 8 rounds it up.
  CHECK(gn::aas_area_time(a, 1, {0, 0, 0}, {50, 0, 0}) == 16);
  a.version = 8;
  CHECK(gn::aas_area_time(a, 1, {0, 0, 0}, {50, 0, 0}) == 17);
  a.settings[1].steepness = 0.5f;  // 100 × (1 + 9.5) × 0.33
  CHECK(gn::aas_area_time(a, 1, {0, 0, 0}, {100, 0, 0}) == 347);
}

TEST(a_version_8_bot_map_s_marks_sit_on_their_own_bits) {
  const gn::AasMarks five = gn::aas_marks(5), eight = gn::aas_marks(8);
  CHECK(five.mover == gn::kAasMover && five.not_red == gn::kAasNotRed && five.bridge != 0);
  CHECK(eight.mover == gn::kAas8Mover && eight.do_not_enter_large == gn::kAas8DoNotEnterLarge);
  CHECK(eight.not_red == 0 && eight.not_blue == 0 && eight.bridge == 0);
  // A route into an area a large body must not enter needs the bit, unless it starts there.
  gn::Aas a = two_rooms();
  a.version = 8;
  a.settings[2].contents = gn::kAas8DoNotEnterLarge;
  gn::AasRoutes routes = gn::aas_routes(a);
  int32_t time = 0, way = 0;
  CHECK((routes.area_tfl[2] & gn::tfl::kDoNotEnterLarge) != 0);
  CHECK(gn::aas_route(routes, 1, nullptr, 2, gn::tfl::kDefault, time, way));  // the goal's own
  // In a version 5 map the same bit is a mover's, which bars nothing.
  a.version = 5;
  gn::AasRoutes old = gn::aas_routes(a);
  CHECK((old.area_tfl[2] & gn::tfl::kDoNotEnterLarge) == 0);
}

TEST(a_bot_map_naming_no_box_uses_the_standard_body) {
  ge::shooter::Vec3f mins, maxs;
  gn::aas_presence_box(two_rooms(), gn::kAasPresenceCrouch, mins, maxs);
  CHECK(mins.z == -24 && maxs.z == 8 && maxs.x == 15);
}

TEST(a_route_across_takes_the_walk_and_needs_the_walk_bit) {
  const gn::Aas a = two_rooms();
  CHECK(gn::tfl_of(gn::Travel::walk) == gn::tfl::kWalk);
  gn::AasRoutes routes = gn::aas_routes(a);
  int32_t time = 0, way = 0;
  CHECK(gn::aas_route(routes, 1, nullptr, 2, gn::tfl::kDefault, time, way));
  CHECK(way == 1);
  CHECK(time >= 20);
  CHECK(!gn::aas_route(routes, 1, nullptr, 2, gn::tfl::kSwim, time, way));
}

TEST(a_jump_needs_the_run_speed_that_covers_the_gap_in_its_time_aloft) {
  gn::AasPhysics body;
  body.gravity = 800;
  body.max_velocity = 320;
  float speed = 0;
  // Up at 400: half a second rising, half falling back to the same height, one second aloft.
  CHECK(gn::aas_jump_run_speed(body, 400, {0, 0, 0}, {300, 0, 0}, speed));
  CHECK(speed == 300);
  CHECK(!gn::aas_jump_run_speed(body, 400, {0, 0, 0}, {400, 0, 0}, speed));
  CHECK(speed == 320);
  CHECK(!gn::aas_jump_run_speed(body, 400, {0, 0, 0}, {0, 0, 200}, speed));  // too high
}

TEST(a_direction_turns_into_view_angles) {
  // Along x: level, yaw 0; along y exactly a quarter turn; straight up: pitch a quarter turn
  // back, yaw 0.
  const auto along_x = gn::to_angles({1, 0, 0});
  CHECK(along_x.x == 0 && along_x.y == 0 && along_x.z == 0);
  CHECK(gn::to_angles({0, 2, 0}).y == 90);
  CHECK(gn::to_angles({0, -2, 0}).y == 270);
  CHECK(gn::to_angles({0, 0, 5}).x == -90);
  CHECK(gn::yaw_of({0, 0, 5}) == 0);
  CHECK(gn::to_angles({1, 0, 1}).x == -45);    // up is negative
  CHECK(gn::to_angles({1, 0, -1}).x == -315);  // down is the same, a whole turn back
}
