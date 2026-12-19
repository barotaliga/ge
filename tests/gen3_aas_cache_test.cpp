// The kit's route cache (gen3/aas_cache.hpp) on its own: a cache over two rooms written and read
// back the same, its lump checksums, fitting its bot map or refused, its tables seeded into the
// routes, its sight rows, and damage refused with the part named.
//
// ge:summary Test: the route cache alone: read back, checksums, fit, seeded routes, sight, damage
// ge:keywords test aas route-cache rcd aas_cache_read aas_cache_bytes aas_cache_fits
// ge:keywords aas_cache_seed aas_cache_sees aas_lump_crc
// ge:skill gen3 bots testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_cache.hpp"
#include "gen3/aas_route.hpp"

namespace gn = ge::gen3;

namespace {

// Area 1 west of x = 0 and area 2 east of it, one cluster, a walk each way (version 8).
gn::Aas two_rooms() {
  gn::Aas a;
  a.version = 8;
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

constexpr int32_t kAllowed = gn::tfl::kWalk | gn::tfl::kAir;

gn::AasCache cache_of(const gn::Aas& a) {
  gn::AasCache c;
  c.area_count = 3;
  c.cluster_count = 2;
  const gn::AasLumpCrcs crc = gn::aas_lump_crcs(a);
  c.area_crc = crc.areas, c.cluster_crc = crc.clusters, c.way_crc = crc.ways;
  c.portal_tables.push_back({1, 2, {64, 0, 0}, 1, kAllowed, 0.5f, {}, {}});  // no portals
  // To area 2 from cluster 1's two way areas: 777 from area 1 by its first way, 1 at the goal.
  c.area_tables.push_back({1, 2, {64, 0, 0}, 1, kAllowed, 2.5f, {777, 1}, {0, 0}});
  c.sight = {{}, {0b110}, {0b110}};
  c.floor = {{0, 0, 0}, {-64, 0, 0}, {64, 0, 0}};
  return c;
}

}  // namespace

TEST(the_lump_checksum_is_the_ccitt_one_from_all_ones) {
  const uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  CHECK(gn::aas_lump_crc(digits) == 0x29B1);
  CHECK(gn::aas_lump_crc({}) == 0xFFFF);
}

TEST(a_route_cache_reads_back_what_was_written) {
  const gn::AasCache c = cache_of(two_rooms());
  const std::vector<uint8_t> bytes = gn::aas_cache_bytes(c);
  // The header, two tables of 48 + 3n + 4 bytes, two sight rows of one run pair after area 0's
  // empty one, and a floor point an area.
  CHECK(bytes.size() == 36 + 52 + (52 + 6) + (4 + 4 + 4 + 4 + 4) + 3 * 12);
  gn::AasCache read;
  std::string error;
  CHECK_MSG(gn::aas_cache_read(bytes, read, error), error);
  CHECK(read.area_tables.size() == 1 && read.portal_tables.size() == 1);
  CHECK(read.area_tables[0].time[0] == 777 && read.area_tables[0].allowed == kAllowed);
  CHECK(read.area_tables[0].used == 2.5f && read.area_tables[0].goal_centre.x == 64);
  CHECK(read.floor[1].x == -64);
  CHECK(gn::aas_cache_bytes(read) == bytes);
}

TEST(a_route_cache_fits_only_its_bot_map) {
  const gn::Aas a = two_rooms();
  const gn::AasCache c = cache_of(a);
  std::string why;
  CHECK_MSG(gn::aas_cache_fits(c, a, true, why), why);
  gn::Aas changed = a;
  changed.ways[1].time = 21;  // another way: the counts still match, the checksum does not
  CHECK(gn::aas_cache_fits(c, changed, false, why));
  CHECK(!gn::aas_cache_fits(c, changed, true, why));
  CHECK(why.find("checksums") != std::string::npos);
  changed = a;
  changed.areas.push_back(changed.areas[2]);
  changed.settings.push_back(changed.settings[2]);
  CHECK(!gn::aas_cache_fits(c, changed, false, why));
  CHECK(why.find("areas") != std::string::npos);
}

TEST(a_seeded_route_reads_the_cache_s_table) {
  const gn::Aas a = two_rooms();
  gn::AasRoutes routes = gn::aas_routes(a);
  int32_t worked = 0, way = 0;
  CHECK(gn::aas_route(routes, 1, nullptr, 2, kAllowed, worked, way));
  CHECK(worked != 777);
  gn::AasRoutes seeded = gn::aas_routes(a);
  gn::aas_cache_seed(seeded, cache_of(a));
  int32_t cached = 0;
  CHECK(gn::aas_route(seeded, 1, nullptr, 2, kAllowed, cached, way));
  CHECK(cached == 777);
  CHECK(way == 1);  // area 1's first way
  // Other travel bits are not the cache's: worked out as before.
  CHECK(gn::aas_route(seeded, 1, nullptr, 2, kAllowed | gn::tfl::kJump, cached, way));
  CHECK(cached == worked);
}

TEST(an_area_sees_what_its_row_marks) {
  const gn::AasCache c = cache_of(two_rooms());
  CHECK(gn::aas_cache_sees(c, 1, 2));
  CHECK(gn::aas_cache_sees(c, 2, 1));
  CHECK(!gn::aas_cache_sees(c, 1, 0));
  CHECK(!gn::aas_cache_sees(c, 0, 1));  // no row
  CHECK(!gn::aas_cache_sees(c, 1, 9));  // outside
}

TEST(a_long_sight_row_is_split_into_runs_of_at_most_255) {
  gn::AasCache c;
  c.area_count = 600;
  c.cluster_count = 1;
  c.sight.assign(600, {});
  c.sight[1].assign(10, ~uint64_t{0});  // area 1 sees all 600
  c.floor.assign(600, {});
  const std::vector<uint8_t> bytes = gn::aas_cache_bytes(c);
  gn::AasCache read;
  std::string error;
  CHECK_MSG(gn::aas_cache_read(bytes, read, error), error);
  CHECK(gn::aas_cache_sees(read, 1, 599) && gn::aas_cache_sees(read, 1, 0));
  CHECK(!gn::aas_cache_sees(read, 2, 1));
  CHECK(gn::aas_cache_bytes(read) == bytes);
}

TEST(damage_is_refused_with_the_part_named) {
  const std::vector<uint8_t> good = gn::aas_cache_bytes(cache_of(two_rooms()));
  gn::AasCache read;
  std::string error;
  std::vector<uint8_t> bad = good;
  bad[0] = 'X';
  CHECK(!gn::aas_cache_read(bad, read, error) && error.find("MERC") != std::string::npos);
  bad = good;
  bad[4] = 14;
  CHECK(!gn::aas_cache_read(bad, read, error) && error.find("version 14") != std::string::npos);
  bad.assign(good.begin(), good.begin() + 80);
  CHECK(!gn::aas_cache_read(bad, read, error) && error.find("ends inside") != std::string::npos);
  bad = good;
  bad.push_back(0);
  CHECK(!gn::aas_cache_read(bad, read, error) && error.find("after") != std::string::npos);
}
