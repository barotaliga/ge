// What holds a figure up (kits/brush/floor.hpp): in a map with brushes a plain floor, a slope at
// any height of it and a curved patch count, though none of the last two is a solid cell; air above
// them, a wall beside and water do not. In the first family the cells answer.
//
// ge:summary Tests the floor under a figure: flat, slope, curved patch, ledge, air, wall, water
// ge:keywords test floor-finder floor-under slope curved-patch ledge standing footing
// ge:skill brush testing
#include <string>
#include <vector>

#include "brush/floor.hpp"
#include "brush/read.hpp"
#include "brush/survey.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;

constexpr int32_t kSolid = 1, kWater = 0x20;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1,
                   int32_t contents = kSolid) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, contents, "world/ground");
}

// A floor whose top is 0, a wall, a slope rising 1 in 2 toward +y, a pool past the floor's edge
// and, in the family that has them, a rounded bank 48 high at its crest.
br::Map ground(br::Family family) {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-256, -512, -16, 512, 512, 0));
  m.push_back(box(256, -512, 0, 272, 512, 256));
  m.push_back(box(-512, -512, -128, -256, 512, -16, kWater));
  br::WorldBrush slope = box(-128, 0, 0, 0, 128, 64);
  const float up[3] = {0, -1, 2};
  br::add_side(&slope, up, 0, "world/ground");
  m.push_back(slope);
  if (family == br::Family::v46) {
    w.patches.resize(1);
    br::WorldPatch bank;
    for (int j = 0; j < 3; ++j) {
      const float y = -450 + float(j) * 100;
      bank.points.insert(bank.points.end(), {86, y, 0, 150, y, 96, 214, y, 0});
    }
    w.patches[0].push_back(bank);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error, family), error);
  br::Map map;
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  return map;
}

bool under(br::FloorFinder& f, float x, float y, float z) {
  const float p[3] = {x, y, z};
  return f.under(p);
}

}  // namespace

TEST(a_floor_a_slope_and_a_ledge_hold_a_figure_and_air_walls_and_water_do_not) {
  for (const br::Family family : {br::Family::v38, br::Family::v46}) {
    const br::Map map = ground(family);
    br::FloorFinder f(map, kSolid);
    CHECK(under(f, 50, -100, 0) && under(f, 50, -100, 0.5f));
    CHECK(!under(f, 50, -100, 12));
    CHECK(under(f, -264, 0, 0));   // over the ledge's edge
    CHECK(!under(f, -300, 0, 0));  // past it
    CHECK(!under(f, 238, -100, 40));
    CHECK(!under(f, -400, 0, -40));
    // Up the slope: a player's box, 15 to a side, rests on its uphill edge.
    for (int at = 20; at < 100; at += 7) {
      const auto y = float(at);
      CHECK(under(f, -64, y, (y + 15) / 2));
      CHECK(!under(f, -64, y, (y + 15) / 2 + 12));
    }
  }
}

TEST(a_curved_patch_holds_a_figure_where_no_cell_is_solid) {
  const br::Map map = ground(br::Family::v46);
  br::FloorFinder f(map, kSolid);
  const float crest[3] = {150, -350, 48 - 3};
  CHECK(br::cell_at(map, crest) != br::Cell::solid);
  CHECK(under(f, 150, -350, 48));
  CHECK(!under(f, 150, -350, 60));
}

TEST(the_first_family_is_answered_by_its_cells) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v29, &bytes, &error), error);
  br::Map map;
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  // The hall's floor, found from inside it.
  float z = 64;
  for (float p[3] = {256, 192, z}; z > -512 && br::cell_at(map, p) != br::Cell::solid; p[2] = --z) {
  }
  br::FloorFinder f(map, kSolid);
  CHECK(under(f, 256, 192, z + 1));
  CHECK(!under(f, 256, 192, z + 20));
}
