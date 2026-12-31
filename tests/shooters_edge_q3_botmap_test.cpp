// A bot map built from a map file, its space (games/q3/server/q3_botmap_space.hpp): a closed room
// with a crawlway under a low slab, written as a version 38 map, gives open space where a standing
// box fits, space only a ducked box fits under the slab, solid inside the slab and nothing outside
// the walls; a mover's and a pusher's volumes are kept as marks, never walls; the brush reader's
// fixture of rooms builds in both the family that keeps brushes and the one that keeps cells, its
// start standing in the open; every area beside a curve and a slope that meet the floor edge-on is
// closed, and a body walks over them; two rooms are parted at their doorway into routing clusters;
// a map with no bot map that fits it has one built at its start and kept by its checksum, a stale
// one set aside.
//
// ge:summary Tests a bot map's space built from a map: standing, ducked-only, solid, outside, marks
// ge:keywords q3 bot-map aas-build botmap q3_botmap_space test presence crawlway m83c
// ge:skill bots shooter testing
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "core/busy.hpp"
#include "core/prng.hpp"
#include "core/side_work.hpp"
#include "shooter/body_boxes.hpp"
#include "shooter/brush_contents.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_aas_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/games/q3/server/q3_botmap.hpp"

namespace {

namespace br = ge::bsp;
namespace sv = shooters_edge::server;

constexpr int32_t kBoth = sv::kQ3AasPresenceStand | sv::kQ3AasPresenceCrouch;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1,
                   int32_t contents = 1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, contents);
}

// A room 256 across and 128 high, its far half under a slab 48 over the floor; a pusher's volume
// in the near half and a door brush model in the far wall's gap.
br::Map crawl_room() {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -16, 272, 272, 0), box(-16, -16, 128, 272, 272, 144),
      box(-16, -16, 0, 0, 272, 128),   box(256, -16, 0, 272, 272, 128),
      box(0, -16, 0, 256, 0, 128),     box(0, 256, 0, 256, 272, 128),
      box(128, 0, 48, 256, 256, 128),
  };
  w.models.push_back(world);
  w.models.push_back({box(16, 16, 0, 48, 48, 8, 0x80000)});  // a pusher's volume
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "64 128 24"}};
  br::Entity pad;
  pad.pairs = {{"classname", "trigger_push"}, {"model", "*1"}};
  w.entities = {spawn, pad};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  return map;
}

int32_t fits_at(const sv::Q3BotSpace& s, double x, double y, double z) {
  const double at[3] = {x, y, z};
  return s.presence[static_cast<size_t>(ge::gen3::botmap_leaf_at(s, at))];
}

int32_t holds_at(const sv::Q3BotSpace& s, double x, double y, double z) {
  const double at[3] = {x, y, z};
  return s.holds[static_cast<size_t>(ge::gen3::botmap_leaf_at(s, at))];
}

TEST(a_room_gives_standing_space_and_a_crawlway_ducked_only_space) {
  const br::Map map = crawl_room();
  sv::Q3BotSpace s;
  std::string error;
  CHECK(ge::gen3::botmap_space(map, s, error));
  CHECK(s.seeds == 1 && s.buried_seeds == 0);
  // Open: the middle of a standing box anywhere from 24 over the floor to 32 under the ceiling.
  CHECK(fits_at(s, 64, 128, 24.5) == kBoth);
  CHECK(fits_at(s, 64, 128, 95) == kBoth);
  CHECK(fits_at(s, 64, 128, 97) == sv::kQ3AasPresenceCrouch);  // ducked under the ceiling
  CHECK(fits_at(s, 64, 128, 125) == 0);
  CHECK(fits_at(s, 14, 128, 60) == 0);  // closer to the wall than half a box
  // Under the slab only a ducked box fits, and no closer to its edge than half a box.
  CHECK(fits_at(s, 192, 128, 28) == sv::kQ3AasPresenceCrouch);
  CHECK(fits_at(s, 192, 128, 43) == sv::kQ3AasPresenceCrouch);
  CHECK(fits_at(s, 192, 128, 45) == 0);
  CHECK(fits_at(s, 192, 128, 80) == 0);  // inside the slab
  CHECK(fits_at(s, 120, 128, 60) == 0);
  // Outside the walls nothing is open.
  CHECK(fits_at(s, -100, 128, 60) == 0);
  CHECK(fits_at(s, 128, 128, 300) == 0);
  CHECK(s.standing > 0 && s.ducked_only > 0);
}

TEST(a_pushers_volume_is_a_mark_not_a_wall) {
  const br::Map map = crawl_room();
  sv::Q3BotSpace s;
  std::string error;
  CHECK(ge::gen3::botmap_space(map, s, error));
  CHECK(s.marks == 1);
  CHECK(fits_at(s, 32, 32, 28) == kBoth);
  CHECK((holds_at(s, 32, 32, 28) & sv::kQ3AasJumpPad) != 0);
  CHECK((holds_at(s, 200, 200, 28) & sv::kQ3AasJumpPad) == 0);
}

TEST(the_fixture_of_rooms_builds_from_brushes_and_from_cells) {
  for (const br::Family family : {br::Family::v46, br::Family::v29}) {
    std::vector<uint8_t> bytes;
    std::string error;
    br::Map map;
    CHECK(br::write_bsp(br::sample_fixture(), family, &bytes, &error));
    CHECK(br::read_bsp(bytes, &map, &error));
    sv::Q3BotSpace s;
    CHECK(ge::gen3::botmap_space(map, s, error));
    CHECK(s.standing > 0);
    CHECK(s.seeds > s.buried_seeds);
  }
}

// The areas of the crawl room: stored, read back, and every probe's area fits what the space did.
TEST(the_crawl_rooms_areas_are_stored_and_read_back) {
  const br::Map map = crawl_room();
  sv::Q3BotSpace s;
  std::string error;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 1234, areas, error));
  CHECK(areas.areas > 0 && areas.areas <= areas.leaves);
  CHECK(areas.grounded > 0 && areas.floors > 0);
  const std::vector<uint8_t> bytes = ge::gen3::aas_bytes(areas.aas);
  sv::Q3Aas back;
  CHECK(ge::gen3::aas_read(bytes, back, error));
  CHECK(back.map_checksum == 1234);
  CHECK(back.areas.size() == areas.aas.areas.size());
  const auto presence_at = [&](float x, float y, float z) {
    const int32_t a = ge::gen3::aas_area_at(back, {x, y, z});
    return a == 0 ? 0 : back.settings[static_cast<size_t>(a)].presence;
  };
  CHECK(presence_at(64, 128, 24.5f) == kBoth);
  CHECK(presence_at(64, 128, 97) == sv::kQ3AasPresenceCrouch);
  CHECK(presence_at(192, 128, 28) == sv::kQ3AasPresenceCrouch);
  CHECK(presence_at(192, 128, 80) == 0);
  CHECK(presence_at(-100, 128, 60) == 0);
  // Standing on the floor: the area is on the ground and its floor face is under the probe.
  const int32_t floor_area = ge::gen3::aas_area_at(back, {64, 128, 24.5f});
  CHECK((back.settings[static_cast<size_t>(floor_area)].flags & sv::kQ3AasGrounded) != 0);
  CHECK(ge::gen3::aas_ground_face(back, floor_area, {64, 128, 24.5f}) > 0);
  // The jump pad's area holds the pad.
  const int32_t pad = ge::gen3::aas_area_at(back, {32, 32, 28});
  CHECK((back.settings[static_cast<size_t>(pad)].contents & sv::kQ3AasJumpPad) != 0);
}

// A step up: the floor beside the step and the floor on it are different areas, and the air over
// the lower floor never shares an area with the upper floor.
TEST(a_floor_is_never_beside_a_drop_in_one_area) {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -16, 272, 272, 0), box(-16, -16, 256, 272, 272, 272),
      box(-16, -16, 0, 0, 272, 256),   box(256, -16, 0, 272, 272, 256),
      box(0, -16, 0, 256, 0, 256),     box(0, 256, 0, 256, 272, 256),
      box(128, 0, 0, 256, 256, 64),
  };
  w.models.push_back(world);
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "64 128 24"}};
  w.entities = {spawn};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  const sv::Q3Aas& a = areas.aas;
  const int32_t low = ge::gen3::aas_area_at(a, {64, 128, 30});
  const int32_t high = ge::gen3::aas_area_at(a, {192, 128, 94});
  const int32_t over_low = ge::gen3::aas_area_at(a, {64, 128, 120});
  CHECK(low > 0 && high > 0 && over_low > 0);
  CHECK(low != high);
  CHECK(over_low != high);
  CHECK(ge::gen3::aas_ground_face(a, high, {192, 128, 94}) > 0);
}

// A closed room whose far half is raised by `rise`, its areas and ways built.
sv::Q3Aas ledge_room(float rise, bool ladder = false) {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -16, 272, 272, 0), box(-16, -16, 256, 272, 272, 272),
      box(-16, -16, 0, 0, 272, 256),   box(256, -16, 0, 272, 272, 256),
      box(0, -16, 0, 256, 0, 256),     box(0, 256, 0, 256, 272, 256),
      box(128, 0, 0, 256, 256, rise),
  };
  // A ladder against the ledge's face, as tall as the ledge.
  if (ladder)
    world.push_back(
        box(120, 112, 0, 128, 144, rise, ge::shooter::kSqSolid | ge::shooter::kSqLadder));
  w.models.push_back(world);
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "64 128 24"}};
  w.entities = {spawn};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  sv::Q3BotWays ways;
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  return areas.aas;
}

// The kind of the way from the area at `from` into the area at `to`, or 0 when there is none.
int32_t way_kind(const sv::Q3Aas& a, ge::shooter::Vec3f from, ge::shooter::Vec3f to) {
  const int32_t i = ge::gen3::aas_area_at(a, from), j = ge::gen3::aas_area_at(a, to);
  if (i <= 0 || j <= 0) return -1;
  const sv::Q3AasAreaSettings& s = a.settings[static_cast<size_t>(i)];
  for (int32_t k = 0; k < s.way_count; ++k) {
    const sv::Q3AasWay& w = a.ways[(static_cast<size_t>(s.first_way) + static_cast<size_t>(k))];
    if (w.area == j) return static_cast<int32_t>(ge::gen3::travel_of(w));
  }
  return 0;
}

TEST(a_step_is_walked_a_barrier_jumped_and_a_wall_left) {
  const auto kind = [](sv::Q3Travel t) { return static_cast<int32_t>(t); };
  const sv::Q3Aas step = ledge_room(16);
  CHECK(way_kind(step, {64, 128, 30}, {192, 128, 46}) == kind(sv::Q3Travel::walk));
  CHECK(way_kind(step, {192, 128, 46}, {64, 128, 30}) == kind(sv::Q3Travel::walk));
  const sv::Q3Aas barrier = ledge_room(28);
  CHECK(way_kind(barrier, {64, 128, 30}, {192, 128, 58}) == kind(sv::Q3Travel::barrier_jump));
  CHECK(way_kind(barrier, {192, 128, 58}, {64, 128, 30}) == kind(sv::Q3Travel::walk_off_ledge));
  const sv::Q3Aas wall = ledge_room(96);
  CHECK(way_kind(wall, {64, 128, 30}, {192, 128, 126}) == 0);
  CHECK(way_kind(wall, {192, 128, 126}, {64, 128, 30}) == kind(sv::Q3Travel::walk_off_ledge));
  CHECK(wall.clusters.size() == 2 && wall.clusters[1].way_area_count > 0);
}

// Whether any chain of ways leads from the area at `from` to the area at `to`.
bool reaches(const sv::Q3Aas& a, ge::shooter::Vec3f from, ge::shooter::Vec3f to) {
  const int32_t i = ge::gen3::aas_area_at(a, from), j = ge::gen3::aas_area_at(a, to);
  if (i <= 0 || j <= 0) return false;
  std::vector<int32_t> line = {i};
  std::vector<bool> seen(a.areas.size(), false);
  seen[static_cast<size_t>(i)] = true;
  while (!line.empty()) {
    const int32_t at = line.back();
    line.pop_back();
    if (at == j) return true;
    const sv::Q3AasAreaSettings& s = a.settings[static_cast<size_t>(at)];
    for (int32_t k = 0; k < s.way_count; ++k) {
      const int32_t next = a.ways[(static_cast<size_t>(s.first_way) + static_cast<size_t>(k))].area;
      if (next <= 0 || seen[static_cast<size_t>(next)]) continue;
      seen[static_cast<size_t>(next)] = true;
      line.push_back(next);
    }
  }
  return false;
}

// A long hall far from the map's middle whose floor is broken by banks: a curved patch rises across
// it, and a slanted brush laid along the patch's slope meets the floor edge-on.
struct Banks {
  static constexpr float kX = 2968, kY = 4024, kLong = 1536, kWide = 256;
  sv::Q3BotSpace space;
  sv::Q3BotAreas areas;
};

// The banks' heights are drawn from `seed`.
Banks hall_of_banks(uint32_t seed) {
  ge::core::Rng rng{seed};
  const auto between = [&](double lo, double hi) {
    return static_cast<float>(ge::core::range(rng, lo, hi));
  };
  constexpr float x0 = Banks::kX, y0 = Banks::kY, x1 = x0 + Banks::kLong, y1 = y0 + Banks::kWide;
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(x0 - 16, y0 - 16, -16, x1 + 16, y1 + 16, 0),
      box(x0 - 16, y0 - 16, 256, x1 + 16, y1 + 16, 272),
      box(x0 - 16, y0 - 16, 0, x0, y1 + 16, 256),
      box(x1, y0 - 16, 0, x1 + 16, y1 + 16, 256),
      box(x0, y0 - 16, 0, x1, y0, 256),
      box(x0, y1, 0, x1, y1 + 16, 256),
  };
  w.patches.emplace_back();
  for (int bank = 0; bank < 5; ++bank) {
    const float at = x0 + 160 + static_cast<float>(bank) * 256;
    const float rise = between(10, 50), skew = between(-6, 10), foot = between(-4, 4);
    // Up along x and down again, askew from one side of the hall to the other.
    br::WorldPatch patch;
    for (int row = 0; row < 3; ++row)
      for (int col = 0; col < 3; ++col) {
        patch.points.push_back(at + static_cast<float>(col) * 64);
        patch.points.push_back(y0 + static_cast<float>(row) * 128);
        patch.points.push_back(col == 1 ? rise + skew * static_cast<float>(row)
                                        : foot * static_cast<float>(row));
      }
    w.patches[0].push_back(patch);
    // The brush under it: its top starts on the floor's own line, along the patch's first slope.
    br::WorldBrush wedge = box(at, y0 + 64, -8, at + 60, y0 + 192, 64);
    const float slope = rise / 64, length = std::sqrt(1 + slope * slope);
    const float n[3] = {-slope / length, 0, 1 / length};
    br::add_side(&wedge, n, n[0] * at);
    world.push_back(wedge);
  }
  w.models.push_back(world);
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "3040 4152 25"}};
  w.entities = {spawn};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  Banks out;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v46));
  CHECK(br::read_bsp(bytes, &map, &error));
  CHECK(ge::gen3::botmap_space(map, out.space, error));
  CHECK(out.space.patches > 0);
  CHECK(ge::gen3::botmap_areas(out.space, 0, out.areas, error));
  sv::Q3BotWays ways;
  ge::gen3::botmap_ways(out.areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(),
                        ways);
  return out;
}

// The areas whose bounds run out past the region the map was built in.
int32_t open_areas(const Banks& hall) {
  const auto& lo = hall.space.tree.lo;
  const auto& hi = hall.space.tree.hi;
  const sv::Q3Aas& a = hall.areas.aas;
  int32_t open = 0;
  for (size_t i = 1; i < a.areas.size(); ++i) {
    const ge::shooter::Vec3f &least = a.areas[i].mins, &most = a.areas[i].maxs;
    const float mins[3] = {least.x, least.y, least.z}, maxs[3] = {most.x, most.y, most.z};
    bool out = false;
    for (size_t k = 0; k < 3; ++k) out = out || mins[k] < lo[k] - 1 || maxs[k] > hi[k] + 1;
    open += out ? 1 : 0;
  }
  return open;
}

// The corners of the faces between the tree's leaves that lie out past the region.
int32_t far_corners(const Banks& hall) {
  const auto& lo = hall.space.tree.lo;
  const auto& hi = hall.space.tree.hi;
  int32_t far = 0;
  for (const auto& portal : hall.space.tree.portals)
    for (const auto& c : portal.w)
      for (size_t k = 0; k < 3; ++k) far += c[k] < lo[k] - 1 || c[k] > hi[k] + 1 ? 1 : 0;
  return far;
}

TEST(an_area_by_a_curve_and_a_slope_meeting_the_floor_edge_on_is_closed) {
  // Halls whose faces lie a hair apart: a side lost in the first left a bank with no way over it,
  // and in the others an area with no end.
  for (const uint32_t seed : {64u, 67u, 193u, 224u, 333u}) {
    const Banks hall = hall_of_banks(seed);
    const sv::Q3Aas& a = hall.areas.aas;
    CHECK(a.areas.size() > 1);
    CHECK(open_areas(hall) == 0);
    CHECK(far_corners(hall) == 0);
    // A body walks the hall's length over every bank, both ways, at each side and in the middle.
    for (const float y : {4048.0f, 4152.0f, 4256.0f}) {
      CHECK(reaches(a, {3040, y, 25}, {4470, y, 25}));
      CHECK(reaches(a, {4470, y, 25}, {3040, y, 25}));
    }
  }
}

TEST(a_ladder_up_a_wall_is_climbed_to_the_ledge_and_back_down) {
  const sv::Q3Aas bare = ledge_room(160);
  CHECK(!reaches(bare, {64, 128, 30}, {192, 128, 190}));
  const sv::Q3Aas climb = ledge_room(160, true);
  CHECK(ge::gen3::aas_against_ladder(climb, {104, 128, 60}));
  CHECK(!ge::gen3::aas_against_ladder(climb, {64, 40, 60}));
  CHECK(reaches(climb, {64, 128, 30}, {192, 128, 190}));
  CHECK(reaches(climb, {192, 128, 190}, {64, 128, 30}));
  // Every ladder way starts or ends in an area against the ladder.
  int32_t ladders = 0;
  for (size_t i = 1; i < climb.areas.size(); ++i) {
    const sv::Q3AasAreaSettings& s = climb.settings[i];
    for (int32_t k = 0; k < s.way_count; ++k)
      if (ge::gen3::travel_of(
              climb.ways[(static_cast<size_t>(s.first_way) + static_cast<size_t>(k))]) ==
          sv::Q3Travel::ladder) {
        ++ladders;
        const int32_t to =
            climb.ways[(static_cast<size_t>(s.first_way) + static_cast<size_t>(k))].area;
        CHECK((s.flags | climb.settings[static_cast<size_t>(to)].flags) & sv::kQ3AasLadder);
      }
  }
  CHECK(ladders > 0);
}

// A pool in the near half of a room, its water 8 under the far half's floor, and that floor's
// edge (a slab `lip` deep) reaching `over` out above the water.
sv::Q3Aas pool_room(float over) {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -144, 272, 272, -128), box(-16, -16, 256, 272, 272, 272),
      box(-16, -16, -128, 0, 272, 256),    box(256, -16, -128, 272, 272, 256),
      box(0, -16, -128, 256, 0, 256),      box(0, 256, -128, 256, 272, 256),
      box(128, 0, -128, 256, 256, 0),      box(0, 0, -128, 128, 256, -8, 32),
  };
  if (over > 0) world.push_back(box(128 - over, 0, -4, 128, 256, 0));
  w.models.push_back(world);
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "192 128 24"}};
  w.entities = {spawn};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  sv::Q3BotWays ways;
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  return areas.aas;
}

TEST(a_water_jump_climbs_out_under_a_floor_edge_that_overhangs_the_pool) {
  const auto water_jump = static_cast<int32_t>(sv::Q3Travel::water_jump);
  for (const float over : {0.0f, 8.0f}) {
    const sv::Q3Aas pool = pool_room(over);
    CHECK(way_kind(pool, {64, 128, -40}, {192, 128, 30}) == water_jump);
  }
}

// A tall room: a platform 512 high, a lava pit 128 across at its foot, then a low floor.
sv::Q3Aas lava_drop_room() {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -144, 528, 272, -128), box(-16, -16, 640, 528, 272, 656),
      box(-16, -16, -128, 0, 272, 640),    box(512, -16, -128, 528, 272, 640),
      box(0, -16, -128, 512, 0, 640),      box(0, 256, -128, 512, 272, 640),
      box(0, 0, -128, 128, 256, 512),      box(256, 0, -128, 512, 256, 0),
      box(128, 0, -128, 256, 256, -32, 8),
  };
  w.models.push_back(world);
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "384 128 24"}};
  w.entities = {spawn};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  sv::Q3BotWays ways;
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  return areas.aas;
}

TEST(a_long_drop_over_lava_is_aimed_onto_the_floor_beyond_its_edge) {
  const sv::Q3Aas a = lava_drop_room();
  CHECK(way_kind(a, {64, 128, 540}, {384, 128, 30}) ==
        static_cast<int32_t>(sv::Q3Travel::walk_off_ledge));
}

// A room split by a lava pit that a flat door (brush model 1) lies over, with `flags` as the
// door's spawn flags and `name` its name (empty: none, so it opens when someone comes near); its
// areas built.
sv::Q3Aas trap_door_room(const std::string& flags, const std::string& name = "trap") {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -144, 528, 272, -128), box(-16, -16, 256, 528, 272, 272),
      box(-16, -16, -128, 0, 272, 256),    box(512, -16, -128, 528, 272, 256),
      box(0, -16, -128, 512, 0, 256),      box(0, 256, -128, 512, 272, 256),
      box(0, 0, -128, 128, 256, 0),        box(384, 0, -128, 512, 256, 0),
      box(128, 0, -128, 384, 256, -32, 8),
  };
  w.models.push_back(world);
  w.models.push_back({box(128, 0, -8, 384, 256, 0)});
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "64 128 24"}};
  br::Entity door;
  door.pairs = {{"classname", "func_door"}, {"model", "*1"}, {"spawnflags", flags}};
  if (!name.empty()) door.pairs.emplace_back("targetname", name);
  w.entities = {spawn, door};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  return areas.aas;
}

// A shut door lying flat over lava that something else opens is a floor a bot walks; one left
// out of deathmatch is not there at all, and one that opens when someone comes near slides away
// under whoever steps on it, so it is a wall a bot keeps clear of.
TEST(a_trap_door_over_lava_is_a_floor_unless_it_is_left_out_or_opens_on_its_own) {
  const sv::Q3Aas shut = trap_door_room("0");
  const int32_t on_door = ge::gen3::aas_area_at(shut, {256, 128, 30});
  CHECK(on_door > 0);
  CHECK(ge::gen3::aas_ground_face(shut, on_door, {256, 128, 30}) > 0);
  const sv::Q3Aas gone = trap_door_room("2048");
  const int32_t over_pit = ge::gen3::aas_area_at(gone, {256, 128, 30});
  CHECK(over_pit <= 0 || ge::gen3::aas_ground_face(gone, over_pit, {256, 128, 30}) <= 0);
  const sv::Q3Aas sliding = trap_door_room("0", "");
  const int32_t over_slide = ge::gen3::aas_area_at(sliding, {256, 128, 30});
  CHECK(over_slide <= 0 || ge::gen3::aas_ground_face(sliding, over_slide, {256, 128, 30}) <= 0);
}

// Two ledges with a pit too wide to jump between them, and a train (brush model 1) shuttling
// across at the ledges' height between two path corners: ridden both ways.
// A pit 384 wide between two floors and a train (brush model 1) over it from the near floor's
// edge, its stops `stops` (name, next, origin, wait); its ways built.
sv::Q3Aas pit_with_train(const std::vector<std::array<std::string, 4>>& stops) {
  const auto pairs_of = [](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    return e;
  };
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -272, 912, 272, -256), box(-16, -16, 256, 912, 272, 272),
      box(-16, -16, -256, 0, 272, 256),    box(896, -16, -256, 912, 272, 256),
      box(0, -16, -256, 896, 0, 256),      box(0, 256, -256, 896, 272, 256),
      box(0, 0, -256, 256, 256, 0),        box(640, 0, -256, 896, 256, 0),
  };
  w.models.push_back(world);
  w.models.push_back({box(256, 64, -16, 352, 192, 0)});
  w.entities = {
      pairs_of({{"classname", "info_player_deathmatch"}, {"origin", "128 128 24"}}),
      pairs_of({{"classname", "func_train"}, {"model", "*1"}, {"target", stops[0][0]}}),
  };
  for (const auto& [name, next, origin, wait] : stops)
    w.entities.push_back(pairs_of({{"classname", "path_corner"},
                                   {"targetname", name},
                                   {"target", next},
                                   {"origin", origin},
                                   {"wait", wait}}));
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  sv::Q3BotWays ways;
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  return areas.aas;
}

TEST(a_train_between_two_corners_carries_across_a_pit_both_ways) {
  const sv::Q3Aas aas =
      pit_with_train({{{"near", "far", "256 64 -16", "0"}, {"far", "near", "544 64 -16", "0"}}});
  const auto bob = static_cast<int32_t>(sv::Q3Travel::func_bob);
  CHECK(way_kind(aas, {128, 128, 30}, {768, 128, 30}) == bob);
  CHECK(way_kind(aas, {768, 128, 30}, {128, 128, 30}) == bob);
}

TEST(a_train_with_a_round_of_stops_carries_only_along_its_legs) {
  // Across the pit, back halfway, then home: the far floor is reached, the near one not by train.
  const sv::Q3Aas aas = pit_with_train({{{"near", "far", "256 64 -16", "0"},
                                         {"far", "half", "544 64 -16", "0"},
                                         {"half", "near", "400 64 -16", "0"}}});
  const auto bob = static_cast<int32_t>(sv::Q3Travel::func_bob);
  CHECK(way_kind(aas, {128, 128, 30}, {768, 128, 30}) == bob);
  CHECK(way_kind(aas, {768, 128, 30}, {128, 128, 30}) != bob);
  // A stop where the train waits for a trigger: no way at all.
  const sv::Q3Aas held = pit_with_train({{{"near", "far", "256 64 -16", "0"},
                                          {"far", "half", "544 64 -16", "-1"},
                                          {"half", "near", "400 64 -16", "0"}}});
  CHECK(way_kind(held, {128, 128, 30}, {768, 128, 30}) != bob);
}

// A tall room whose far part is a ledge 160 high, with `entities` beside the spawn and `model`
// (when given) as brush model 1; its ways built.
sv::Q3Aas high_ledge_room(std::vector<br::Entity> entities,
                          const std::vector<br::WorldBrush>& model, sv::Q3BotWays& ways) {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -16, 272, 272, 0), box(-16, -16, 512, 272, 272, 528),
      box(-16, -16, 0, 0, 272, 512),   box(256, -16, 0, 272, 272, 512),
      box(0, -16, 0, 256, 0, 512),     box(0, 256, 0, 256, 272, 512),
      box(160, 0, 0, 256, 256, 160),
  };
  w.models.push_back(world);
  if (!model.empty()) w.models.push_back(model);
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "48 128 24"}};
  w.entities = {spawn};
  for (br::Entity& e : entities) w.entities.push_back(std::move(e));
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  return areas.aas;
}

br::Entity entity_of(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A rocket launcher on a ledge too high to jump: a blast jump goes up; with no item, none does.
TEST(a_blast_jump_goes_up_to_a_weapon_on_a_high_ledge) {
  const auto kind = [](sv::Q3Travel t) { return static_cast<int32_t>(t); };
  sv::Q3BotWays ways;
  const sv::Q3Aas a = high_ledge_room(
      {entity_of({{"classname", "weapon_rocketlauncher"}, {"origin", "208 128 184"}})}, {}, ways);
  CHECK(ways.by_kind[static_cast<size_t>(sv::Q3Travel::rocket_jump)] > 0);
  CHECK(way_kind(a, {48, 128, 30}, {208, 128, 190}) == kind(sv::Q3Travel::rocket_jump));
  const int32_t goal = ge::gen3::aas_area_at(a, {208, 128, 190});
  CHECK(goal > 0 && (a.settings[static_cast<size_t>(goal)].flags & sv::kQ3AasBlastGoal) != 0);
  sv::Q3BotWays bare;
  const sv::Q3Aas b = high_ledge_room({}, {}, bare);
  CHECK(bare.by_kind[static_cast<size_t>(sv::Q3Travel::rocket_jump)] == 0);
  CHECK(way_kind(b, {48, 128, 30}, {208, 128, 190}) == 0);
}

// A lift beside the ledge, its top level with it: the ride goes from beside its foot up onto the
// ledge, and the way names the lift's model and its travel.
TEST(a_lift_carries_from_beside_its_foot_onto_the_ledge) {
  sv::Q3BotWays ways;
  const sv::Q3Aas a =
      high_ledge_room({entity_of({{"classname", "func_plat"}, {"model", "*1"}, {"height", "152"}})},
                      {box(96, 96, 152, 160, 160, 160)}, ways);
  CHECK(ways.by_kind[static_cast<size_t>(sv::Q3Travel::elevator)] > 0);
  bool rides = false;
  for (const sv::Q3AasWay& w : a.ways)
    if (ge::gen3::travel_of(w) == sv::Q3Travel::elevator) {
      rides = rides || (w.face == 1 && w.edge == 152 && w.end.z > 160 && w.start.z < 60);
    }
  CHECK(rides);
}

// A tall room with a platform at its far end, a jump pad aimed onto the platform and a teleporter
// into a second, closed room; the ways built.
TEST(a_teleporter_and_a_jump_pad_lead_where_they_send_a_body) {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      // the tall room, x 0..256
      box(-16, -16, -16, 272, 272, 0),
      box(-16, -16, 512, 272, 272, 528),
      box(-16, -16, 0, 0, 272, 512),
      box(256, -16, 0, 272, 272, 512),
      box(0, -16, 0, 256, 0, 512),
      box(0, 256, 0, 256, 272, 512),
      box(160, 0, 0, 256, 256, 160),
      // the closed room, x 512..768
      box(496, -16, -16, 784, 272, 0),
      box(496, -16, 128, 784, 272, 144),
      box(496, -16, 0, 512, 272, 128),
      box(768, -16, 0, 784, 272, 128),
      box(512, -16, 0, 768, 0, 128),
      box(512, 256, 0, 768, 272, 128),
  };
  w.models.push_back(world);
  w.models.push_back({box(16, 112, 0, 48, 144, 8, 0x80000)});  // the pad
  w.models.push_back({box(64, 16, 0, 112, 64, 64, 0x40000)});  // the teleporter
  const auto entity = [](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    return e;
  };
  w.entities = {
      entity({{"classname", "info_player_deathmatch"}, {"origin", "64 200 24"}}),
      entity({{"classname", "info_player_deathmatch"}, {"origin", "640 128 24"}}),
      entity({{"classname", "trigger_push"}, {"model", "*1"}, {"target", "up"}}),
      entity({{"classname", "target_position"}, {"targetname", "up"}, {"origin", "208 128 260"}}),
      entity({{"classname", "trigger_teleport"}, {"model", "*2"}, {"target", "there"}}),
      entity({{"classname", "misc_teleporter_dest"},
              {"targetname", "there"},
              {"origin", "640 128 24"},
              {"angle", "0"}}),
  };
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  sv::Q3BotWays ways;
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  const sv::Q3Aas& a = areas.aas;
  const auto kind = [](sv::Q3Travel t) { return static_cast<int32_t>(t); };
  CHECK(ways.by_kind[static_cast<size_t>(sv::Q3Travel::teleport)] > 0);
  CHECK(ways.by_kind[static_cast<size_t>(sv::Q3Travel::jump_pad)] > 0);
  CHECK(way_kind(a, {32, 128, 30}, {208, 128, 190}) == kind(sv::Q3Travel::jump_pad));
  CHECK(way_kind(a, {88, 40, 30}, {640, 128, 40}) == kind(sv::Q3Travel::teleport));
}

}  // namespace

// Two rooms side by side with pillars in each, a wall between them with one doorway through it;
// its ways built.
sv::Q3Aas two_rooms(sv::Q3BotWays& ways) {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -16, 544, 272, 0), box(-16, -16, 192, 544, 272, 208),
      box(-16, -16, 0, 0, 272, 192),   box(528, -16, 0, 544, 272, 192),
      box(0, -16, 0, 528, 0, 192),     box(0, 256, 0, 528, 272, 192),
      box(256, 0, 0, 272, 96, 192),    box(256, 160, 0, 272, 256, 192),
      box(256, 96, 96, 272, 160, 192),
  };
  // Pillars in both rooms, so each room's floor is cut into areas enough to be worth a cluster.
  for (const float x : {48.0f, 176.0f, 320.0f, 448.0f})
    for (const float y : {48.0f, 176.0f}) world.push_back(box(x, y, 0, x + 32, y + 32, 192));
  w.models.push_back(world);
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "64 128 24"}};
  w.entities = {spawn};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  return areas.aas;
}

// The doorway parts the rooms into two clusters, and a route still runs from one to the other.
TEST(a_doorway_parts_two_rooms_into_clusters_a_route_crosses) {
  sv::Q3BotWays ways;
  const sv::Q3Aas a = two_rooms(ways);
  CHECK(ways.clusters.portals > 0);
  CHECK(ways.clusters.clusters >= 2);
  const int32_t here = ge::gen3::aas_area_at(a, {64, 128, 30});
  const int32_t there = ge::gen3::aas_area_at(a, {464, 128, 30});
  const int32_t door = ge::gen3::aas_area_at(a, {264, 128, 30});
  CHECK(here > 0 && there > 0 && door > 0);
  const int32_t c_here = a.settings[static_cast<size_t>(here)].cluster;
  const int32_t c_there = a.settings[static_cast<size_t>(there)].cluster;
  CHECK(c_here > 0 && c_there > 0 && c_here != c_there);
  CHECK(a.settings[static_cast<size_t>(door)].cluster < 0);
  // Every portal parts two clusters and is listed by both.
  for (size_t p = 1; p < a.portals.size(); ++p) {
    const sv::Q3AasPortal& portal = a.portals[p];
    CHECK(portal.front > 0 && portal.back > 0 && portal.front != portal.back);
    for (const int32_t c : {portal.front, portal.back}) {
      const sv::Q3AasCluster& k = a.clusters[static_cast<size_t>(c)];
      bool listed = false;
      for (int32_t i = 0; i < k.portal_count; ++i)
        listed |= a.portal_index[(static_cast<size_t>(k.first_portal) + static_cast<size_t>(i))] ==
                  static_cast<int32_t>(p);
      CHECK(listed);
    }
  }
  sv::Q3AasRoutes routes = ge::gen3::aas_routes(a);
  int32_t time = 0, way = 0;
  const ge::shooter::Vec3f from{64, 128, 30}, back{464, 128, 30};
  CHECK(ge::gen3::aas_route(routes, here, &from, there, sv::q3tfl::kDefault, time, way));
  CHECK(time > 0 && way > 0);
  CHECK(ge::gen3::aas_route(routes, there, &back, here, sv::q3tfl::kDefault, time, way));
  CHECK(time > 0 && way > 0);
}

namespace {

bool said_has(const std::vector<std::string>& said, const std::string& words) {
  for (const std::string& line : said)
    if (line.find(words) != std::string::npos) return true;
  return false;
}

TEST(a_teleporter_standing_on_its_own_pad_sends_to_its_destination) {
  br::BrushWorld w;
  std::vector<br::WorldBrush> world = {
      box(-16, -16, -16, 272, 272, 0), box(-16, -16, 128, 272, 272, 144),
      box(-16, -16, 0, 0, 272, 128),   box(256, -16, 0, 272, 272, 128),
      box(0, -16, 0, 256, 0, 128),     box(0, 256, 0, 256, 272, 128),
      box(496, -16, -16, 784, 272, 0), box(496, -16, 128, 784, 272, 144),
      box(496, -16, 0, 512, 272, 128), box(768, -16, 0, 784, 272, 128),
      box(512, -16, 0, 768, 0, 128),   box(512, 256, 0, 768, 272, 128),
  };
  w.models.push_back(world);
  const auto entity = [](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    return e;
  };
  w.entities = {
      entity({{"classname", "info_player_deathmatch"}, {"origin", "64 200 24"}}),
      entity({{"classname", "info_player_deathmatch"}, {"origin", "640 200 24"}}),
      entity({{"classname", "misc_teleporter"}, {"origin", "128 64 24"}, {"target", "there"}}),
      entity({{"classname", "misc_teleporter_dest"},
              {"targetname", "there"},
              {"origin", "640 64 24"},
              {"angle", "90"}}),
  };
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  sv::Q3BotSpace s;
  CHECK(ge::gen3::botmap_space(map, s, error));
  sv::Q3BotAreas areas;
  CHECK(ge::gen3::botmap_areas(s, 0, areas, error));
  sv::Q3BotWays ways;
  ge::gen3::botmap_ways(areas.aas, map, ge::gen3::bot_settings(), sv::q3_bot_blast_gear(), ways);
  CHECK(ways.by_kind[static_cast<size_t>(sv::Q3Travel::teleport)] > 0);
  CHECK(way_kind(areas.aas, {128, 64, 34}, {640, 200, 30}) ==
        static_cast<int32_t>(sv::Q3Travel::teleport));
}

}  // namespace

// A map with no bot map has one built at its start and kept; the next start takes the kept one,
// bit for bit; a shipped bot map made from another version of the map is set aside, one made from
// this map file is taken; other movement settings key another kept file.
TEST(a_bot_map_is_built_at_the_start_kept_by_checksum_and_a_stale_one_set_aside) {
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v46, &bsp, &error));
  std::string shipped;  // the bot map beside the map file (empty: none)
  const auto read = [&](const std::string& path, std::string& bytes) {
    if (path == "maps/room.bsp") {
      bytes.assign(bsp.begin(), bsp.end());
      return true;
    }
    if (path != "maps/room.aas" || shipped.empty()) return false;
    bytes = shipped;
    return true;
  };
  const std::filesystem::path folder =
      std::filesystem::temp_directory_path() / "shooters_edge_q3_botmap_test_keep";
  std::error_code ec;
  std::filesystem::remove_all(folder, ec);
  const sv::Q3BotMapFiles files = ge::gen3::botmap_files(read, folder.string());
  const sv::Q3BotSettings settings = ge::gen3::bot_settings();
  const sv::Q3BotBlastGear gear = sv::q3_bot_blast_gear();

  sv::Q3Aas built;
  std::vector<std::string> said;
  CHECK(ge::gen3::botmap_for("room", files, settings, gear, built, said, error) ==
        sv::Q3BotMapFrom::built);
  CHECK(said_has(said, "Built a bot map for room"));
  CHECK(built.areas.size() > 1);
  const std::string key = ge::gen3::botmap_key("room", built.map_checksum, settings, gear);
  CHECK(std::filesystem::exists(folder / key));

  sv::Q3Aas kept;
  said.clear();
  CHECK(ge::gen3::botmap_for("room", files, settings, gear, kept, said, error) ==
        sv::Q3BotMapFrom::kept);
  CHECK(said.empty());
  CHECK(ge::gen3::aas_bytes(kept) == ge::gen3::aas_bytes(built));

  sv::Q3Aas stale = built;  // made from another version of the map
  stale.map_checksum ^= 1;
  const std::vector<uint8_t> stale_bytes = ge::gen3::aas_bytes(stale);
  shipped.assign(stale_bytes.begin(), stale_bytes.end());
  sv::Q3Aas taken;
  said.clear();
  CHECK(ge::gen3::botmap_for("room", files, settings, gear, taken, said, error) ==
        sv::Q3BotMapFrom::kept);
  CHECK(said_has(said, "another version of the map"));

  const std::vector<uint8_t> fitting = ge::gen3::aas_bytes(built);
  shipped.assign(fitting.begin(), fitting.end());
  said.clear();
  CHECK(ge::gen3::botmap_for("room", files, settings, gear, taken, said, error) ==
        sv::Q3BotMapFrom::shipped);

  sv::Q3BotSettings heavier = settings;
  ge::gen3::bot_setting_set(heavier, "phys_gravity", "1000");
  CHECK(ge::gen3::botmap_key("room", built.map_checksum, heavier, gear) != key);
  CHECK(ge::gen3::botmap_key("room", built.map_checksum ^ 1, settings, gear) != key);

  // Another game's player boxes (cr_player_collision) get a bot map of their own, never the
  // shipped one, which only fits the game's own body.
  sv::Q3BotSettings quake2 = settings;
  quake2.body = &ge::shooter::kQ2Body;
  CHECK(ge::gen3::botmap_key("room", built.map_checksum, quake2, gear) != key);
  said.clear();
  CHECK(ge::gen3::botmap_for("room", files, quake2, gear, taken, said, error) ==
        sv::Q3BotMapFrom::built);
  std::filesystem::remove_all(folder, ec);
}

// A build nobody waits for any more ends with no bot map and keeps no file; one watched to its end
// is the same bytes as one not watched, and its share done only rises, to 1.
TEST(a_bot_map_being_built_can_be_given_up_and_says_how_far_it_is) {
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v46, &bsp, &error));
  int kept = 0;
  sv::Q3BotMapFiles files;
  files.read = [&](const std::string& path, std::string& bytes) {
    if (path != "maps/room.bsp") return false;
    bytes.assign(bsp.begin(), bsp.end());
    return true;
  };
  int listed = 0;  // the builds the player reads of: the ones beside a game
  files.keep_write = [&](const std::string&, const std::string&) {
    for (const ge::core::BusyRow& row : ge::core::busy_rows())
      listed += row.words == "Mapping room";
    return ++kept > 0;
  };
  const sv::Q3BotSettings settings = ge::gen3::bot_settings();
  const sv::Q3BotBlastGear gear = sv::q3_bot_blast_gear();
  std::vector<std::string> said;

  ge::core::SideJob left;
  left.give_up();
  sv::Q3Aas none;
  CHECK(ge::gen3::botmap_for("room", files, settings, gear, none, said, error, &left) ==
        sv::Q3BotMapFrom::none);
  CHECK(said.empty() && kept == 0);
  CHECK(left.share() < 1);

  ge::core::SideJob watch;
  sv::Q3Aas watched, alone;
  CHECK(ge::gen3::botmap_for("room", files, settings, gear, watched, said, error, &watch) ==
        sv::Q3BotMapFrom::built);
  CHECK(ge::gen3::botmap_for("room", files, settings, gear, alone, said, error) ==
        sv::Q3BotMapFrom::built);
  CHECK(kept == 2 && listed == 1 && !ge::core::anyone_busy());
  CHECK(watch.share() == 1);
  CHECK(ge::gen3::aas_bytes(watched) == ge::gen3::aas_bytes(alone));

  // Each stage given up from another thread, wherever it is by then, ends with nothing to use; one
  // left alone reads done.
  br::Map map;
  CHECK(br::read_bsp(bsp, &map, &error));
  const auto stops_wherever_asked = [](auto&& stage) {
    for (int tenth = -1; tenth < 10; ++tenth) {
      ge::core::SideJob job;
      if (tenth < 0) job.give_up();
      std::atomic<bool> ended{false};
      std::thread watcher([&] {
        while (!ended && job.share() < tenth / 10.0) std::this_thread::yield();
        if (!ended) job.give_up();
      });
      const bool whole = stage(job.leg());
      ended = true;
      watcher.join();
      // Whole though given up: the word came after its last step.
      if (whole ? job.share() < 1 : !job.given_up()) return false;
      if (whole && tenth < 0) return false;
    }
    ge::core::SideJob left_alone;
    return stage(left_alone.leg()) && left_alone.share() == 1;
  };
  ge::gen3::BotSpace space;
  CHECK(stops_wherever_asked([&](const ge::core::Leg& leg) {
    return ge::gen3::botmap_space(map, space, error, nullptr, leg);
  }));
  ge::gen3::BotAreas areas;
  CHECK(stops_wherever_asked([&](const ge::core::Leg& leg) {
    return ge::gen3::botmap_areas(space, 1, areas, error, leg);
  }));
  CHECK(stops_wherever_asked([&](const ge::core::Leg& leg) {
    sv::Q3Aas aas = areas.aas;
    ge::gen3::BotWays ways;
    return ge::gen3::botmap_ways(aas, map, settings, gear, ways, leg);
  }));
}

TEST(q3_bot_boxes_follow_the_players_body) {
  const std::vector<sv::Q3BotBox> own = ge::gen3::bot_boxes();
  CHECK(own.size() == 2);
  CHECK(own[0].maxs[0] == 15.0 && own[0].maxs[2] == 32.0 && own[1].maxs[2] == 4.0);
  // The ducked box sits as far below the game's own ducked box as the body's crouch does.
  const std::vector<sv::Q3BotBox> q2 = ge::gen3::bot_boxes(&ge::shooter::kQ2Body);
  CHECK(q2[0].maxs[0] == 16.0 && q2[0].mins[0] == -16.0 && q2[0].maxs[2] == 32.0);
  CHECK(q2[1].maxs[2] == -8.0);
  // A body that never crouches is cut for its standing box twice.
  const std::vector<sv::Q3BotBox> q1 = ge::gen3::bot_boxes(&ge::shooter::kQ1Body);
  CHECK(q1[1].maxs[2] == q1[0].maxs[2]);
}
