// Palette light (engine/render/palette_light.hpp): a distance's step both ways round and held to
// the last, a sloped rule's rows between its lowest and highest, a light past the last level, and a
// number drawn through a table.
//
// ge:summary Tests for palette light: distance steps, sloped rules, rows, numbers through a table
// ge:keywords test palette light_row distance_step sloped_rule lit_number bands
// ge:skill render testing
#include <string>
#include <vector>

#include "check.hpp"
#include "render/palette_light.hpp"

using namespace ge::render;

TEST(a_distance_falls_in_steps_held_to_the_last) {
  PaletteLightRule r;
  r.steps = 8;
  r.scale = 2;
  CHECK(distance_step(r, 0) == 0);
  CHECK(distance_step(r, 0.49f) == 0 && distance_step(r, 0.5f) == 1);
  CHECK(distance_step(r, 3.5f) == 7 && distance_step(r, 1e30f) == 7);
  r.inverse = true;  // nearer, higher
  CHECK(distance_step(r, 4) == 0 && distance_step(r, 2) == 1 && distance_step(r, 1) == 2);
  CHECK(distance_step(r, 0) == 7 && distance_step(r, -3) == 7);
}

TEST(a_slope_fills_its_rows_between_the_lowest_and_the_highest) {
  PaletteSlope s;
  s.lights = 4;
  s.steps = 6;
  s.first = 12.5;
  s.per_light = -4;
  s.per_step = 1.5;
  s.lowest = 1;
  s.highest = 15;
  const PaletteLightRule r = sloped_rule(s);
  CHECK(r.rows.size() == 24);
  CHECK(r.rows[0] == 12 && r.rows[1] == 14 && r.rows[2] == 15 && r.rows[5] == 15);
  CHECK(r.rows[6] == 8 && r.rows[7] == 10);
  CHECK(r.rows[18] == 1 && r.rows[23] == 8);
  CHECK(light_row(r, 1, 1.0f) == 10);
  CHECK(light_row(r, 99, 0.0f) == 1);  // brighter than the last level: the last
}

TEST(a_number_goes_through_its_row) {
  std::vector<uint8_t> table(512);
  for (size_t i = 0; i < 256; ++i) {
    table[i] = static_cast<uint8_t>(i);
    table[256 + i] = static_cast<uint8_t>(i / 2);
  }
  CHECK(lit_number(table, 0, 200) == 200 && lit_number(table, 1, 200) == 100);
  CHECK(lit_number(table, 2, 200) == 200);  // no such row
}
