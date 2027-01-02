// A PICTURE KEPT IN COLUMNS: what sprites, wall patches, the status bar and menus are stored as.
// A header (width, height and where the picture's own origin is from its top left), then a place
// for each column; a column is runs of pixels ("posts"), each with the row it starts at, so what
// no run covers is see-through. Pixels are palette indices.
//
// The runs are kept as the file has them, for a drawer that walks columns, over the lump's own
// bytes: a wall made of one patch reads on past a run's end (texture.hpp). `flatten` lays them out
// as a rectangle with a mask for anything that wants rows. A run that reaches below the picture
// is kept whole and cut by `flatten`.
//
// A FLOOR PICTURE has no header: 64 rows of 64 indices.
//
// ge:summary Pictures in columns of pixel runs, laid flat with a mask, and 64 by 64 floors
// ge:keywords picture patch column post run transparent mask origin offsets flat floor ceiling
// ge:keywords palette-index flatten read_picture read_flat
// ge:skill gen1
// ge:test tests/gen1_picture_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen1/lump.hpp"
#include "gen1/pixels.hpp"

namespace ge::gen1 {

inline constexpr int kFlatSide = 64;

// A run of pixels down a column: `length` of them from row `top`, at `at` in the lump.
struct Post {
  int top = 0, length = 0;
  uint32_t at = 0;
};

struct Picture {
  int width = 0, height = 0;
  int left = 0, top = 0;  // the origin, in pixels right of and below the top left corner
  std::vector<uint32_t> column_first;  // width + 1: column c's runs are [c]..[c + 1] of `posts`
  std::vector<Post> posts;
  std::vector<uint32_t> column_at;  // each column's place in the lump
  std::vector<uint8_t> bytes;       // the lump

  std::span<const Post> column(int c) const {
    const uint32_t from = column_first[size_t(c)], to = column_first[size_t(c) + 1];
    return std::span<const Post>(posts).subspan(from, to - from);
  }
};

using Flat = std::array<uint8_t, size_t{kFlatSide} * kFlatSide>;

bool read_picture(Bytes bytes, std::string_view where, Picture* out, std::string* error);
Pixels flatten(const Picture& picture);
// A floor: the lump's first 4096 bytes (one that holds more is taken by them alone).
bool read_flat(Bytes bytes, std::string_view where, Flat* out, std::string* error);

}  // namespace ge::gen1
