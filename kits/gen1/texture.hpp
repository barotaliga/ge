// WALL PICTURES BUILT OF PATCHES. An archive lists its patches by name (`PNAMES`) and its wall
// pictures (`TEXTURE1`, `TEXTURE2`): a name, a size and the patches it is made of with the place
// of each. The lists' pictures are counted on, and a picture is known by its number; number 0 is
// "no picture", whatever the first list's first one holds.
//
// PUT TOGETHER (`build_texture`), a picture comes in the two ways it is drawn:
// - `wall`, for a wall with nothing behind it. A column one patch covers is that patch's own
//   column, from its first pixel on: the patch's height in the picture does not count, and where
//   its runs end the lump's next bytes are drawn. A column more patches cover is laid out in the
//   picture's height, the last patch over the ones before it, and gaps are colour 0. A wall
//   drawer walks 128 rows before it starts again, so a lower picture has rows past its height:
//   the lump's next bytes, or the next laid-out column.
// - `grate`, for a picture with a view through it: the runs at their own rows, gaps open.
//
// ge:summary Wall pictures: the patch list, the picture lists, a picture put together both ways
// ge:keywords texture wall-picture patch pnames texture1 texture2 composite single-patch-column
// ge:keywords missing-patch see-through read_patch_names read_textures find_texture build_texture
// ge:skill gen1
// ge:test tests/gen1_texture_test.cpp
#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen1/lump.hpp"
#include "gen1/picture.hpp"

namespace ge::gen1 {

inline constexpr int kWallRows = 128;  // what a wall drawer walks before it starts again
inline constexpr int kNoTexture = 0;
inline constexpr int kUnknownTexture = -1;

struct PatchPlace {
  int x = 0, y = 0;  // its top left corner in the wall picture; either may lie outside
  int patch = 0;     // in the patch list
};

struct Texture {
  std::string name;
  int width = 0, height = 0;
  std::vector<PatchPlace> patches;
};

struct BuiltTexture {
  Pixels wall;   // max(height, kWallRows) rows, all solid but where no patch covers a column
  Pixels grate;  // height rows
};

// The patch list: names in upper case, by number.
bool read_patch_names(Bytes bytes, std::string_view where, std::vector<std::string>* out,
                      std::string* error);
// A list of wall pictures, added after the ones already in `*out`; `patches` is how many the
// patch list names.
bool read_textures(Bytes bytes, std::string_view where, size_t patches, std::vector<Texture>* out,
                   std::string* error);
// A picture's number by its name (eight letters count, any case, the first wins): kNoTexture for
// a name that starts with `-`, kUnknownTexture when no list has it.
int find_texture(std::span<const Texture> textures, std::string_view name);

// A patch by its number, or nullptr when no open archive has it. It must last through the call.
using FindPatch = std::function<const Picture*(int patch)>;
// The picture put together; refused with the picture's and the patch's names when one is missing.
bool build_texture(const Texture& texture, std::span<const std::string> patch_names,
                   const FindPatch& find, BuiltTexture* out, std::string* error);

}  // namespace ge::gen1
