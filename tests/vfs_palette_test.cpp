// The palette and the colour map (engine/vfs/palette.hpp): both round trip byte for byte, the
// colour map with and without its trailing byte, a level and an index read the right cell, and a
// table of any other size is refused with the sizes named.
//
// ge:summary Tests: the palette and the colour map round trip and refuse a wrong size
// ge:keywords test vfs palette colormap round-trip refuse fullbright
// ge:skill vfs testing
#include <string>
#include <vector>

#include "check.hpp"
#include "vfs/palette.hpp"

namespace vfs = ge::vfs;

TEST(the_palette_and_the_colour_map_round_trip) {
  vfs::Palette pal;
  for (size_t i = 0; i < pal.rgb.size(); ++i) pal.rgb[i] = uint8_t(i * 5);
  vfs::Palette back;
  std::string error;
  CHECK_MSG(vfs::read_palette(vfs::write_palette(pal), &back, &error), error);
  CHECK(back.rgb == pal.rgb);

  vfs::Colormap cm;
  for (size_t i = 0; i < cm.map.size(); ++i) cm.map[i] = uint8_t(i / 256 + i % 256);
  vfs::Colormap got;
  CHECK_MSG(vfs::read_colormap(vfs::write_colormap(cm), &got, &error), error);
  CHECK(got.map == cm.map && got.fullbright == -1);
  CHECK(got.at(10, 20) == 30);
  cm.fullbright = 32;
  const std::vector<uint8_t> bytes = vfs::write_colormap(cm);
  CHECK(bytes.size() == 16385);
  CHECK_MSG(vfs::read_colormap(bytes, &got, &error), error);
  CHECK(got.fullbright == 32);
}

TEST(a_table_of_the_wrong_size_is_refused_naming_the_sizes) {
  vfs::Palette pal;
  std::string error;
  CHECK(!vfs::read_palette(std::vector<uint8_t>(767), &pal, &error));
  CHECK(error.find("767") != std::string::npos && error.find("768") != std::string::npos);
  vfs::Colormap cm;
  CHECK(!vfs::read_colormap(std::vector<uint8_t>(16386), &cm, &error));
  CHECK(error.find("16386") != std::string::npos);
}

TEST(a_set_of_palettes_and_of_light_rows_reads_whole_tables) {
  std::vector<uint8_t> bytes(size_t{3} * 768);
  for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = uint8_t(i / 768 + 1);
  std::vector<vfs::Palette> palettes;
  std::string error;
  CHECK_MSG(vfs::read_palettes(bytes, 2, &palettes, &error), error);
  CHECK(palettes.size() == 3 && palettes[0].rgb[767] == 1 && palettes[2].rgb[0] == 3);
  CHECK(!vfs::read_palettes(bytes, 4, &palettes, &error) && palettes.empty());
  CHECK(error.find("2304") != std::string::npos && error.find("at least 4") != std::string::npos);
  bytes.pop_back();
  CHECK(!vfs::read_palettes(bytes, 1, &palettes, &error));
  CHECK(!vfs::read_palettes({}, 0, &palettes, &error));

  bytes.assign(size_t{34} * 256, 0);
  bytes[size_t{33} * 256 + 7] = 9;
  std::vector<vfs::LightRow> rows;
  CHECK_MSG(vfs::read_light_rows(bytes, 34, &rows, &error), error);
  CHECK(rows.size() == 34 && rows[33][7] == 9 && rows[32][7] == 0);
  CHECK(!vfs::read_light_rows(bytes, 35, &rows, &error) && rows.empty());
}
