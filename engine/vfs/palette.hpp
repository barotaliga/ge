// THE PALETTE AND THE COLOUR MAP: the two tables an indexed picture's colours come from. The
// PALETTE (`gfx/palette.lmp`) is 256 colours of three bytes each, red, green, blue, 768 bytes in
// all. The COLOUR MAP (`gfx/colormap.lmp`) is 64 rows of 256 indices, one row a light level from
// full bright (row 0) to dark (row 63): row r, column i is the index index i is drawn with at
// light level r. The file may carry one trailing byte past the 16384 (the count of full-bright
// columns some tools write); it is read and kept, never required.
//
// SETS: a game may keep several palettes in one file (the plain one, then the same colours tinted
// for a hit, a pickup, a suit) and a light table of its own number of rows. `read_palettes` and
// `read_light_rows` read those: whole tables back to back, as many as the file holds, and at least
// the number the caller will reach for. What each one is for is the game's to say.
//
// The readers refuse a table of the wrong size with the sizes named, and an index in the colour
// map is in range by construction (a byte). `write_palette` and `write_colormap` make both for
// tests and fixtures.
//
// ge:summary Reads and writes palettes, colour maps and light tables of indexed art
// ge:keywords vfs palette colormap colour-map light-level indexed lmp fullbright read write
// ge:keywords palette-set tinted-palettes playpal light-table light-rows read_palettes
// ge:keywords read_light_rows
// ge:skill vfs
// ge:test tests/vfs_palette_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ge::vfs {

inline constexpr size_t kPaletteColours = 256;
inline constexpr size_t kColormapLevels = 64;

struct Palette {
  std::array<uint8_t, 3 * kPaletteColours> rgb{};  // red, green, blue per index
};

struct Colormap {
  std::array<uint8_t, kColormapLevels * kPaletteColours> map{};  // [level * 256 + index]
  int fullbright = -1;  // the trailing byte when the file carries one, else -1

  uint8_t at(int level, uint8_t index) const { return map[size_t(level) * 256 + index]; }
};

// The palette in `bytes` (exactly 768); false with the reason in `*error`.
bool read_palette(std::span<const uint8_t> bytes, Palette* out, std::string* error);
// The colour map in `bytes` (16384, or 16385 with the trailing byte); false with the reason.
bool read_colormap(std::span<const uint8_t> bytes, Colormap* out, std::string* error);

// One row of a light table: the index each index is drawn with.
using LightRow = std::array<uint8_t, kPaletteColours>;
// Every palette in `bytes` (768 each), and every light row (256 each); false with the reason when
// the bytes are no whole number of them or hold fewer than `at_least` (1 or more).
bool read_palettes(std::span<const uint8_t> bytes, size_t at_least, std::vector<Palette>* out,
                   std::string* error);
bool read_light_rows(std::span<const uint8_t> bytes, size_t at_least, std::vector<LightRow>* out,
                     std::string* error);

std::vector<uint8_t> write_palette(const Palette& palette);
std::vector<uint8_t> write_colormap(const Colormap& colormap);

}  // namespace ge::vfs
