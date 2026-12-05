// Quake III Arena's bot map (q3/server/q3_aas.hpp) and its routes (q3_aas_route.hpp): a small map
// of two areas side by side, one way from each into the other, written and read back the same; a
// point's area by the side of the wall it is on; a damaged file refused with the lump and the
// record named; the route across, timed from an area or from a bot's place, and refused when the
// way's kind or the goal's contents are not allowed or the goal is shut.
//
// ge:summary Tests Quake III Arena's bot map: written and read back, a point's area, damage refused
// ge:keywords q3 aas bot-map test q3_aas_read q3_aas_bytes q3_aas_area_at refusal q3_aas_route
// ge:skill bots shooter testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace sh = ge::shooter;

// Two boxes 128 units wide meeting at x = 0: area 1 on the -x side, area 2 on the +x side, a
// walk from each into the other through the face between them; one cluster, numbering its areas
// from 0.
sv::Q3Aas two_rooms() {
  sv::Q3Aas a;
  a.map_checksum = 0x1234567;
  a.boxes = {{sv::kQ3AasPresenceStand, 0, {-15, -15, -24}, {15, 15, 32}}};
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
                {0, sv::kQ3AasGrounded, sv::kQ3AasPresenceStand, 1, 0, 1, 1},
                {0, sv::kQ3AasGrounded, sv::kQ3AasPresenceStand, 1, 1, 1, 2}};
  const int32_t walk = static_cast<int32_t>(sv::Q3Travel::walk);
  a.ways = {{},
            {2, 1, 1, {-1, 0, 0}, {1, 0, 0}, walk, 12},
            {1, -1, 1, {1, 0, 0}, {-1, 0, 0}, walk | sv::kQ3TravelNotBlue, 13}};
  a.nodes = {{}, {0, {-2, -1}}};
  a.clusters = {{}, {2, 2, 0, 0}};
  return a;
}

}  // namespace

TEST(a_bot_map_written_reads_back_the_same) {
  const sv::Q3Aas made = two_rooms();
  const std::vector<uint8_t> bytes = sv::q3_aas_bytes(made);
  sv::Q3Aas read;
  std::string error;
  CHECK_MSG(sv::q3_aas_read(bytes, read, error), error);
  CHECK(read.version == 5 && read.map_checksum == 0x1234567);
  CHECK(read.areas.size() == size_t{3} && read.ways.size() == size_t{3});
  CHECK(read.ways[2].time == 13 && read.ways[2].area == 1);
  CHECK(sv::q3_travel_of(read.ways[2]) == sv::Q3Travel::walk);
  CHECK((read.ways[2].kind & sv::kQ3TravelNotBlue) != 0);
  CHECK(read.areas[2].center.x == 64.0f);
  CHECK(read.face_index[1] == -1);
  CHECK(sv::q3_aas_bytes(read) == bytes);
}

TEST(a_points_area_is_found_by_the_side_of_the_wall) {
  const sv::Q3Aas a = two_rooms();
  CHECK(sv::q3_aas_area_at(a, {-40, 0, 16}) == 1);
  CHECK(sv::q3_aas_area_at(a, {40, 0, 16}) == 2);
  CHECK(sv::q3_aas_area_at(a, {0, 0, 16}) == 1);  // on the wall: the back side's
}

TEST(a_damaged_bot_map_is_refused_with_what_is_wrong) {
  std::string error;
  sv::Q3Aas read;
  std::vector<uint8_t> bytes = sv::q3_aas_bytes(two_rooms());
  bytes[0] = 'X';
  CHECK(!sv::q3_aas_read(bytes, read, error));
  CHECK_MSG(error.find("not a bot map") != std::string::npos, error);

  sv::Q3Aas bad = two_rooms();
  bad.ways[1].area = 9;
  CHECK(!sv::q3_aas_read(sv::q3_aas_bytes(bad), read, error));
  CHECK_MSG(error == "the bot map's way 1 points at area 9, outside 0..2", error);

  bad = two_rooms();
  bad.areas[1].face_count = 5;
  CHECK(!sv::q3_aas_read(sv::q3_aas_bytes(bad), read, error));
  CHECK_MSG(error.find("area 1 runs 5 faces from 1") != std::string::npos, error);

  bytes = sv::q3_aas_bytes(two_rooms());
  bytes.resize(bytes.size() - 3);
  CHECK(!sv::q3_aas_read(bytes, read, error));
  CHECK_MSG(error.find("lump") != std::string::npos, error);
}

TEST(the_route_across_is_timed_and_refused_when_not_allowed) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3AasRoutes routes = sv::q3_aas_routes(a);
  int32_t time = 0, way = 0;
  CHECK(sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK_MSG(time == 13 && way == 1, std::to_string(time) + " " + std::to_string(way));
  // From a bot's own place: a third of the 63 units to the way's start more.
  const sh::Vec3f at{-64, 0, 0};
  CHECK(sv::q3_aas_route(routes, 1, &at, 2, sv::q3tfl::kDefault, time, way));
  CHECK_MSG(time == 13 + 20, std::to_string(time));
  CHECK(sv::q3_aas_route(routes, 2, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(time == 1 && way == 0);
  // Walking not allowed, or air not allowed in the goal: no route.
  CHECK(
      !sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault & ~sv::q3tfl::kWalk, time, way));
  CHECK(!sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kWalk, time, way));
  // The goal shut, then opened again.
  CHECK(sv::q3_aas_open_area(routes, 2, false));
  CHECK(!sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(!sv::q3_aas_open_area(routes, 2, true));
  CHECK(sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(sv::q3_aas_area_time(a, 1, {0, 0, 0}, {300, 0, 0}) == 99);
}
