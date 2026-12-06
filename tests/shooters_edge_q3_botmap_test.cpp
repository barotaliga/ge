// A bot map built from a map file, its space (q3/server/q3_botmap_space.hpp): a closed room with a
// crawlway under a low slab, written as a version 38 map, gives open space where a standing box
// fits, space only a ducked box fits under the slab, solid inside the slab and nothing outside the
// walls; a mover's and a pusher's volumes are kept as marks, never walls; the brush reader's
// fixture of rooms builds in both the family that keeps brushes and the one that keeps cells, its
// start standing in the open.
//
// ge:summary Tests a bot map's space built from a map: standing, ducked-only, solid, outside, marks
// ge:keywords q3 bot-map aas-build botmap q3_botmap_space test presence crawlway m83c
// ge:skill bots shooter testing
#include <cstdint>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_botmap_space.hpp"

namespace {

namespace br = ge::brush;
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
  return s.presence[static_cast<size_t>(sv::q3_botmap_leaf_at(s, at))];
}

int32_t holds_at(const sv::Q3BotSpace& s, double x, double y, double z) {
  const double at[3] = {x, y, z};
  return s.holds[static_cast<size_t>(sv::q3_botmap_leaf_at(s, at))];
}

TEST(a_room_gives_standing_space_and_a_crawlway_ducked_only_space) {
  const br::Map map = crawl_room();
  sv::Q3BotSpace s;
  std::string error;
  CHECK(sv::q3_botmap_space(map, s, error));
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
  CHECK(sv::q3_botmap_space(map, s, error));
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
    CHECK(sv::q3_botmap_space(map, s, error));
    CHECK(s.standing > 0);
    CHECK(s.seeds > s.buried_seeds);
  }
}

}  // namespace
