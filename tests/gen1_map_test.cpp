// The map reader (kits/gen1/read_map.hpp) on the two-room map of write.hpp: everything reads
// back, what is worked out (slants, boxes, each room's lines) is right, and damage is refused
// with the lump and the record: every lump cut short, every number past its list, a tree that
// loops, a grid list with no end. Also where wall pictures hang (wall.hpp).
//
// ge:summary Tests the map reader: round trip, room lines, grid, sight table, refused damage
// ge:keywords test gen1 map read room line side tree loop grid sight refuse mended pegging hang
// ge:skill gen1 testing
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen1/read_map.hpp"
#include "gen1/wall.hpp"
#include "gen1/write.hpp"
#include "sectors/check.hpp"

namespace g1 = ge::gen1;
namespace sc = ge::sectors;
using g1::from_units;
using g1::MapLump;

namespace {

bool read(const g1::MapFixture& lumps, g1::Map* map, std::string* error) {
  return g1::read_map(g1::map_lumps(lumps), "TEST", "SKY", map, error);
}

// The fixture with one 16-bit word of a lump changed: what the reader says of it.
std::string changed(MapLump lump, size_t at, int word) {
  g1::MapFixture lumps = g1::write_map(g1::sample_map());
  lumps[size_t(lump)][at] = uint8_t(word & 255);
  lumps[size_t(lump)][at + 1] = uint8_t((word >> 8) & 255);
  g1::Map map;
  std::string error;
  return read(lumps, &map, &error) ? "read" : error;
}

bool has(const std::string& text, std::string_view part) {
  return text.find(part) != std::string::npos;
}

}  // namespace

TEST(a_map_reads_back) {
  const g1::Map in = g1::sample_map();
  const g1::MapFixture lumps = g1::write_map(in);
  g1::Map map;
  std::string error;
  CHECK_MSG(read(lumps, &map, &error), error);
  CHECK(map.mended.empty());
  CHECK(g1::write_map(map) == lumps);  // every field of every record
  CHECK(map.form.rooms[1].floor.height == from_units(16) &&
        is_sky(map.form, map.form.rooms[1].ceiling));
  const sc::Line& join = map.form.lines[6];
  CHECK(join.front_room == 1 && join.back_room == 0 && join.slant == sc::Slant::along_y);
  CHECK(join.dx.raw == 0 && join.dy == from_units(256) && map.form.lines[0].dx == from_units(-256));
  CHECK(map.form.lines[0].back == sc::kNone && map.form.lines[0].back_room == sc::kNone);
  CHECK(map.leaves[0].room == 0 && map.leaves[1].room == 1);
  CHECK(map.form.sides[6].shift_y == from_units(-4));
  CHECK(!g1::never_sees(map, 0, 1) && !g1::never_sees(map, 1, 0) && g1::never_sees(map, 1, 1));
}

TEST(each_rooms_lines_in_the_maps_order) {
  g1::Map in = g1::sample_map(), map;
  in.form.sides[7].room = 1;  // the joining line now has the east room on both sides
  std::string error;
  CHECK_MSG(read(g1::write_map(in), &map, &error), error);
  const auto east = sc::room_lines(map.form, 1);
  CHECK(std::vector<int>(east.begin(), east.end()) == std::vector<int>({3, 4, 5, 6}));
  CHECK(sc::room_lines(map.form, 0).size() == 3);
  const sc::RoomLines& g = map.form.room_groups[1];
  CHECK(g.box.left == from_units(256) && g.box.top == from_units(256));
  CHECK(g.middle.x == from_units(320) && g.middle.y == from_units(128));
}

TEST(the_grid_keeps_its_leading_entry) {
  g1::Map map;
  std::string error;
  CHECK_MSG(read(g1::write_map(g1::sample_map()), &map, &error), error);
  const g1::Grid& grid = map.grid;
  const int column = g1::grid_block(from_units(300), grid.left);
  const int row = g1::grid_block(from_units(100), grid.bottom);
  CHECK(column == 2 && row == 0);
  const auto lines = g1::grid_lines(grid, column, row);
  CHECK(!lines.empty() && lines[0] == 0);
  CHECK(std::count(lines.begin(), lines.end(), 3) == 1);
  CHECK(g1::grid_block(from_units(-9), grid.left) == -1);
  CHECK(g1::grid_lines(grid, -1, 0).empty() && g1::grid_lines(grid, 0, 3).empty());
}

TEST(every_lump_cut_short_is_refused) {
  const g1::MapFixture whole = g1::write_map(g1::sample_map());
  for (size_t l = 0; l < g1::kMapLumps; l++) {
    g1::MapFixture lumps = whole;
    lumps[l].pop_back();
    g1::Map map;
    std::string error;
    CHECK(!read(lumps, &map, &error));
    CHECK_MSG(has(error, g1::kMapLumpNames[l]) && has(error, "next:"), error);
    CHECK(map.form.lines.empty());  // nothing half read is handed back
  }
}

TEST(a_number_past_its_list_is_named) {
  CHECK(has(changed(MapLump::lines, size_t{14} * 2, 6), "LINEDEFS: line 2 names corner 6 of 6"));
  CHECK(has(changed(MapLump::lines, size_t{14} * 3 + 10, 0xffff), "line 3 has no front side"));
  CHECK(has(changed(MapLump::lines, size_t{14} * 6 + 12, 8), "line 6 names side 8 of 8"));
  CHECK(has(changed(MapLump::sides, 30 * 5 + 28, 2), "SIDEDEFS: side 5 names room 2 of 2"));
  CHECK(has(changed(MapLump::pieces, 6, 7), "SEGS: wall piece 0 names line 7 of 7"));
  CHECK(has(changed(MapLump::pieces, 8, 2), "wall piece 0 runs along side 2"));
  CHECK(has(changed(MapLump::pieces, 8, 1), "the back of line 0, which has none"));
  CHECK(has(changed(MapLump::leaves, 4, 5), "SSECTORS: leaf 1 takes wall pieces 4 to 8 of 8"));
  CHECK(has(changed(MapLump::leaves, 4, 0), "leaf 1 has no wall pieces"));
  CHECK(has(changed(MapLump::branches, 24, 0x8002), "NODES: branch 0 names leaf 2 of 2"));
  CHECK(has(changed(MapLump::branches, 24, 1), "branch 0 names branch 1 of 1"));
  CHECK(has(changed(MapLump::branches, 24, 0), "the tree loops"));
  CHECK(has(changed(MapLump::grid, 8, 0x7000), "BLOCKMAP: block 0's list"));
  CHECK(has(changed(MapLump::grid, 4, 0), "the grid has no blocks"));
}

TEST(a_flag_with_no_back_side_is_mended) {
  g1::Map in = g1::sample_map(), map;
  in.form.lines[2].flags |= sc::kTwoSided;
  in.form.lines[6].flags &= ~sc::kTwoSided;  // a back side and no flag: both facts are kept
  std::string error;
  CHECK_MSG(read(g1::write_map(in), &map, &error), error);
  CHECK(map.mended.size() == 1 && has(map.mended[0], "line 2"));
  CHECK((map.form.lines[2].flags & sc::kTwoSided) == 0);
  CHECK((map.form.lines[6].flags & sc::kTwoSided) == 0 && map.form.lines[6].back_room == 0);
}

TEST(where_wall_pictures_hang) {
  using sc::Edge;
  sc::Form form = g1::sample_map().form;
  sc::finish_form(&form);
  const auto flagged = [&](uint32_t flags) {
    for (sc::Line& l : form.lines) l.flags = flags;
    g1::hang_pictures(&form);
  };
  const sc::Line &wall = form.lines[0], &join = form.lines[6];
  flagged(0);
  CHECK(join.upper == (sc::Hang{Edge::back_ceiling, true}));
  CHECK(join.lower == (sc::Hang{Edge::back_floor, false}));
  CHECK(join.middle == (sc::Hang{Edge::lower_ceiling, false}));
  CHECK(wall.middle == (sc::Hang{Edge::ceiling, false}));
  flagged(g1::kUpperFromTop | g1::kLowerFromBottom);
  CHECK(join.upper == (sc::Hang{Edge::ceiling, false}));
  CHECK(join.lower == (sc::Hang{Edge::ceiling, false}));
  CHECK(join.middle == (sc::Hang{Edge::higher_floor, true}));
  CHECK(wall.middle == (sc::Hang{Edge::floor, true}));
  form.rooms[0].ceiling.picture = form.sky;  // both ceilings are sky now
  flagged(g1::kLowerFromBottom);
  CHECK(join.lower == (sc::Hang{Edge::back_ceiling, false}));
}

TEST(the_form_it_fills_is_whole) {
  g1::Map map;
  std::string error;
  CHECK_MSG(read(g1::write_map(g1::sample_map()), &map, &error), error);
  CHECK(sc::check_form(map.form).empty());
  CHECK(map.form.sides[6].middle == sc::kNoPicture);  // a dash is no picture
  CHECK(map.form.pictures[size_t(map.form.sides[7].lower)].name == "STEP");
}
