// A BOT MAP'S ROUTE CACHE (`maps/<bot map>.rcd`, beside its bot map): the route tables a version
// 8 bot map's routing would otherwise work out at load time, kept so a map starts at once, and
// two things the bot map alone cannot give: which areas see each other, and a point on each area's
// floor. Everything in it can be worked out again from the bot map and the map's solids; a cache
// that does not fit its bot map is dropped and the routes worked out as usual.
//
// - **The file**: the mark `MERC`, version 15, the bot map's area and cluster counts, a 16-bit
//   checksum of each of its area, cluster and way lumps (`aas_lump_crc`), and the counts of the
//   tables that follow: portal tables, then area tables. A table is its own size, the clock when
//   it was last used, its cluster and goal area, the goal's centre and its time at the goal (1),
//   the travel bits it was worked out for (`tfl::`), three words of the writer's own memory
//   (skipped on reading, written as 0), then a time per start (hundredths of a second, 0 out of
//   reach), four unused bytes and a first way per start (an index into the start area's own
//   ways). A portal table has a start per portal; an area table one per area of its cluster that
//   has ways. After the tables, each area's sight row (runs of 0 or 1, each up to 255 long,
//   adding up to the area count; empty for an area with no floor point), then a floor point an
//   area.
// - **Fitting** (`aas_cache_fits`): the counts must match the bot map's; the checksums are
//   compared when asked (shipped files match them).
// - **Seeding** (`aas_cache_seed`): its tables put into the bot routes (aas_route.hpp) as worked
//   out, under the travel bits each was made for, so a query with those bits reads them.
// - **Sight** (`aas_cache_sees`): whether one area's floor point sees another's.
//
// ge:summary A bot map's route cache (.rcd): its route tables, area sight rows and floor points
// ge:keywords aas route-cache rcd routing-cache area-sight floor-point aas_cache_read
// ge:keywords aas_cache_bytes aas_cache_fits aas_cache_seed aas_cache_sees aas_lump_crc crc16
// ge:skill gen3 bots
// ge:test tests/gen3_aas_cache_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gen3/aas.hpp"
#include "gen3/aas_route.hpp"

namespace ge::gen3 {

// One route table: the time to `goal` from each start and the way each takes first.
struct AasCacheTable {
  int32_t cluster = 0;  // an area table's cluster; a portal table's goal's cluster
  int32_t goal = 0;     // the goal area
  sh::Vec3f goal_centre;
  float goal_time = 1;         // the time counted at the goal itself
  int32_t allowed = 0;         // the travel bits it was worked out for
  float used = 0;              // the clock (seconds) when it was last asked for; kept, never read
  std::vector<uint16_t> time;  // per start, hundredths of a second; 0 out of reach
  std::vector<uint8_t> first_way;  // per start: an index into its area's own ways
};

struct AasCache {
  int32_t area_count = 0, cluster_count = 0;
  uint16_t area_crc = 0, cluster_crc = 0, way_crc = 0;  // of the bot map's lumps (aas_lump_crc)
  std::vector<AasCacheTable> portal_tables;             // a start per portal
  std::vector<AasCacheTable> area_tables;  // a start per area of the cluster that has ways
  // Per area: the areas it sees, one bit each (bit j of word j / 64); empty when it has no floor
  // point and so no row.
  std::vector<std::vector<uint64_t>> sight;
  std::vector<sh::Vec3f> floor;  // per area: a point on its floor (0 0 0 where none)
};

// The 16-bit checksum of `bytes` the cache keeps of each lump: polynomial 0x1021, starting at
// 0xFFFF, the bits taken from each byte's top down, nothing folded in at the end.
uint16_t aas_lump_crc(std::span<const uint8_t> bytes);

// The checksums of `aas`'s area, cluster and way lumps, as its file holds them (a version 8 bot
// map's are the same records as version 5's).
struct AasLumpCrcs {
  uint16_t areas = 0, clusters = 0, ways = 0;
};
AasLumpCrcs aas_lump_crcs(const Aas& aas);

// The cache in `bytes` into `out`; false with what is wrong (the part and the record) when the
// file is not one or is damaged.
bool aas_cache_read(std::span<const uint8_t> bytes, AasCache& out, std::string& error);

// The file's bytes for `cache`.
std::vector<uint8_t> aas_cache_bytes(const AasCache& cache);

// Whether `cache` was made for `aas`: its counts, and when `checksums` its lump checksums; false
// with why not.
bool aas_cache_fits(const AasCache& cache, const Aas& aas, bool checksums, std::string& why);

// The cache's tables put into `routes` (made over the bot map it fits) as tables worked out.
void aas_cache_seed(AasRoutes& routes, const AasCache& cache);

// Whether area `from`'s floor point sees area `to`'s; false when either has none.
bool aas_cache_sees(const AasCache& cache, int32_t from, int32_t to);

}  // namespace ge::gen3
