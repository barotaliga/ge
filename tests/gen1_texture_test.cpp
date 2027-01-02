// Wall pictures (kits/gen1/texture.hpp): the lists read back and refused when damaged; a name's
// number; and a picture built both ways, where a column of one patch ignores the patch's height
// and runs on into the lump's bytes, a column of two is laid out with the last on top and colour
// 0 in its gaps, and the rows under a low picture hold what comes next.
//
// ge:summary Tests patch lists, wall picture lists, lookups and the columns of built pictures
// ge:keywords test gen1 texture patch pnames compose single-patch overlap gap missing-patch
// ge:skill gen1 testing
#include <string>
#include <vector>

#include "check.hpp"
#include "gen1/texture.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;

namespace {

g1::Picture patch(int width, int height, uint8_t colour, int gap_row = -1) {
  g1::Pixels p{width, height, {}, {}};
  const size_t n = size_t(width) * size_t(height);
  p.index.assign(n, colour);
  p.solid.assign(n, 1);
  for (int c = 0; gap_row >= 0 && c < width; c++)
    p.solid[size_t(gap_row) * size_t(width) + size_t(c)] = 0;
  g1::Picture out;
  std::string error;
  CHECK_MSG(g1::read_picture(g1::write_picture(p, 0, 0), "PATCH", &out, &error), error);
  return out;
}

uint8_t at(const g1::Pixels& p, int column, int row) {
  return p.index[size_t(row) * size_t(p.width) + size_t(column)];
}
bool solid(const g1::Pixels& p, int column, int row) {
  return p.solid[size_t(row) * size_t(p.width) + size_t(column)] != 0;
}

const std::vector<std::string> kNames = {"PA", "PB"};

std::vector<g1::Texture> two_textures() {
  return {{"AFIRST", 8, 8, {{0, 0, 0}}}, {"MADE", 4, 4, {{0, 1, 0}, {2, 2, 1}}}};
}

}  // namespace

TEST(the_lists_read_back) {
  std::string error;
  std::vector<std::string> names;
  CHECK_MSG(g1::read_patch_names(g1::write_patch_names(kNames), "PNAMES", &names, &error), error);
  CHECK(names == kNames);
  std::vector<g1::Texture> t;
  const std::vector<uint8_t> bytes = g1::write_textures(two_textures());
  CHECK_MSG(g1::read_textures(bytes, "TEXTURE1", 2, &t, &error), error);
  CHECK(t.size() == 2 && t[1].name == "MADE" && t[1].width == 4 && t[1].patches.size() == 2);
  CHECK(t[1].patches[1].x == 2 && t[1].patches[1].y == 2 && t[1].patches[1].patch == 1);
  for (size_t n = 0; n < bytes.size(); n++) {
    std::vector<g1::Texture> none;
    CHECK(!g1::read_textures(g1::Bytes(bytes).first(n), "TEXTURE1", 2, &none, &error));
    CHECK(none.empty());
  }
  CHECK(!g1::read_textures(bytes, "TEXTURE1", 1, &t, &error));
  CHECK_MSG(error.find("MADE uses patch 1 of 1") != std::string::npos, error);
  const std::vector<uint8_t> endless = {255, 255, 255, 255};
  CHECK(!g1::read_patch_names(endless, "PNAMES", &names, &error));
}

TEST(a_name_is_found_in_any_case_and_the_first_wins) {
  std::vector<g1::Texture> t = two_textures();
  t.push_back({"MADE", 64, 64, {}});
  CHECK(g1::find_texture(t, "made") == 1);
  CHECK(g1::find_texture(t, "-") == g1::kNoTexture);
  CHECK(g1::find_texture(t, "NOTHERE") == g1::kUnknownTexture);
}

TEST(columns_of_one_patch_and_of_two) {
  // PA: 4 wide, 4 high, colour 10, row 1 open. PB: 2 wide, 2 high, colour 20.
  const g1::Picture a = patch(4, 4, 10, 1), b = patch(2, 2, 20);
  const auto find = [&](int n) { return n == 0 ? &a : &b; };
  const g1::Texture made = two_textures()[1];  // PA one row down, PB over its right half
  g1::BuiltTexture built;
  std::string error;
  CHECK_MSG(g1::build_texture(made, kNames, find, &built, &error), error);
  CHECK(built.wall.height == g1::kWallRows && built.grate.height == 4);
  // Column 0, PA alone: its first run from the top, its place one row down ignored, then the
  // lump's own bytes: the run's spare byte and the next run's row, length and spare byte.
  CHECK(at(built.wall, 0, 0) == 10 && at(built.wall, 0, 1) == 0);
  CHECK(at(built.wall, 0, 2) == 2 && at(built.wall, 0, 3) == 2 && at(built.wall, 0, 5) == 10);
  CHECK(solid(built.grate, 0, 0) && !solid(built.grate, 0, 1) && solid(built.grate, 0, 3));
  // Column 2, both: PA a row down and cut at the bottom, PB over its last two rows.
  CHECK(at(built.wall, 2, 0) == 0 && at(built.wall, 2, 1) == 10);
  CHECK(at(built.wall, 2, 2) == 20 && at(built.wall, 2, 3) == 20);
  CHECK(!solid(built.grate, 2, 0) && solid(built.grate, 2, 1));
  // Under the picture's four rows: column 3, laid out after column 2, and nothing after that.
  CHECK(at(built.wall, 2, 5) == at(built.wall, 3, 1) && at(built.wall, 2, 7) == 20);
  CHECK(at(built.wall, 3, 5) == 0 && at(built.wall, 2, 9) == 0);
}

TEST(a_missing_patch_is_named) {
  const g1::Picture a = patch(4, 4, 10);
  g1::BuiltTexture built;
  std::string error;
  CHECK(!g1::build_texture(
      two_textures()[1], kNames, [&](int n) -> const g1::Picture* { return n == 0 ? &a : nullptr; },
      &built, &error));
  CHECK_MSG(error.find("MADE") != std::string::npos && error.find("PB") != std::string::npos,
            error);
}
