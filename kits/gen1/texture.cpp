// The lists read, and a picture put together column by column (texture.hpp).
//
// ge:summary Reads the patch and picture lists and builds a wall picture's columns
// ge:keywords texture patch list read compose column single-patch gaps rows wrap
// ge:skill gen1
// ge:test tests/gen1_texture_test.cpp
#include "gen1/texture.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace ge::gen1 {

namespace {

constexpr int kMaxSide = 4096;
constexpr uint32_t kRunHeader = 3;  // a run's row, its length and a spare byte

Pixels blank(int width, int height) {
  const size_t n = size_t(width) * size_t(height);
  return {width, height, std::vector<uint8_t>(n, 0), std::vector<uint8_t>(n, 0)};
}

void put(Pixels& to, int column, int row, uint8_t colour) {
  if (row < 0 || row >= to.height) return;
  const size_t at = size_t(row) * size_t(to.width) + size_t(column);
  to.index[at] = colour;
  to.solid[at] = 1;
}

// A patch's column over `to`, `down` rows below where its runs say.
void lay(Pixels& to, int column, const Picture& patch, int patch_column, int down) {
  for (const Post& run : patch.column(patch_column))
    for (int i = 0; i < run.length; i++)
      put(to, column, down + run.top + i, patch.bytes[run.at + size_t(i)]);
}

// A patch's column as the lump's bytes from its first pixel on.
void lay_bytes(Pixels& to, int column, const Picture& patch, int patch_column) {
  const size_t from = size_t(patch.column_at[size_t(patch_column)]) + kRunHeader;
  for (int row = 0; row < to.height; row++) {
    const size_t at = from + size_t(row);
    put(to, column, row, at < patch.bytes.size() ? patch.bytes[at] : uint8_t{0});
  }
}

// The rows under the picture of a laid-out column: the laid-out columns after it, end to end.
void run_on(Pixels& wall, int height, std::span<const int> laid_out) {
  for (size_t n = 0; n < laid_out.size(); n++) {
    for (int row = height; row < wall.height; row++) {
      const size_t next = n + size_t(row / height);
      uint8_t colour = 0;
      if (next < laid_out.size()) {
        colour = wall.index[size_t(row % height) * size_t(wall.width) + size_t(laid_out[next])];
      }
      put(wall, laid_out[n], row, colour);
    }
  }
}

}  // namespace

bool read_patch_names(Bytes bytes, std::string_view where, std::vector<std::string>* out,
                      std::string* error) {
  LumpReader r(bytes, where, error);
  const uint32_t count = r.u32("the patch count");
  if (!r.need(size_t(count) * 8, "the patch names")) return false;
  std::vector<std::string> names;
  names.reserve(count);
  for (uint32_t i = 0; i < count; i++) names.push_back(r.name("a patch name"));
  *out = std::move(names);
  return true;
}

bool read_textures(Bytes bytes, std::string_view where, size_t patches, std::vector<Texture>* out,
                   std::string* error) {
  LumpReader r(bytes, where, error);
  const uint32_t count = r.u32("the picture count");
  if (!r.need(size_t(count) * 4, "the pictures' places")) return false;
  std::vector<uint32_t> places(count);
  for (uint32_t& at : places) at = r.u32("a picture's place");
  std::vector<Texture> made;
  made.reserve(count);
  for (uint32_t i = 0; i < count; i++) {
    const std::string what = "picture " + std::to_string(i);
    r.seek(places[i], what);
    Texture t;
    t.name = r.name(what);
    r.take(4, what);  // unused
    t.width = r.i16(what);
    t.height = r.i16(what);
    r.take(4, what);  // unused
    const int pieces = r.u16(what);
    if (!r.need(size_t(pieces) * 10, what)) return false;
    if (t.width < 1 || t.width > kMaxSide || t.height < 1 || t.height > kMaxSide) {
      return refuse(error, where,
                    "wall picture " + t.name + " is " + std::to_string(t.width) + " by " +
                        std::to_string(t.height) + ", outside 1.." + std::to_string(kMaxSide));
    }
    for (int k = 0; k < pieces; k++) {
      PatchPlace place;
      place.x = r.i16(what);
      place.y = r.i16(what);
      place.patch = r.u16(what);
      r.take(4, what);  // unused
      if (size_t(place.patch) >= patches) {
        return refuse(error, where,
                      "wall picture " + t.name + " uses patch " + std::to_string(place.patch) +
                          " of " + std::to_string(patches));
      }
      t.patches.push_back(place);
    }
    made.push_back(std::move(t));
  }
  out->insert(out->end(), std::make_move_iterator(made.begin()),
              std::make_move_iterator(made.end()));
  return true;
}

int find_texture(std::span<const Texture> textures, std::string_view name) {
  if (!name.empty() && name[0] == '-') return kNoTexture;
  name = name.substr(0, 8);
  for (size_t i = 0; i < textures.size(); i++)
    if (same_name(textures[i].name, name)) return int(i);
  return kUnknownTexture;
}

bool build_texture(const Texture& texture, std::span<const std::string> patch_names,
                   const FindPatch& find, BuiltTexture* out, std::string* error) {
  std::vector<const Picture*> patches;
  patches.reserve(texture.patches.size());
  for (const PatchPlace& place : texture.patches) {
    const Picture* patch = find(place.patch);
    if (patch == nullptr) {
      *error = "wall picture " + texture.name + ": its patch " + patch_names[size_t(place.patch)] +
               " is in none of the open archives; next: open the archive this one was made for "
               "under it, or leave it out (skill: gen1)";
      return false;
    }
    patches.push_back(patch);
  }
  BuiltTexture built{blank(texture.width, std::max(texture.height, kWallRows)),
                     blank(texture.width, texture.height)};
  std::vector<int> laid_out;
  for (int c = 0; c < texture.width; c++) {
    size_t covering = 0, last = 0;
    for (size_t k = 0; k < patches.size(); k++) {
      const int inside = c - texture.patches[k].x;
      if (inside < 0 || inside >= patches[k]->width) continue;
      covering++;
      last = k;
    }
    if (covering == 0) continue;
    if (covering == 1) {
      const int inside = c - texture.patches[last].x;
      lay_bytes(built.wall, c, *patches[last], inside);
      lay(built.grate, c, *patches[last], inside, 0);
      continue;
    }
    laid_out.push_back(c);
    for (size_t k = 0; k < patches.size(); k++) {
      const int inside = c - texture.patches[k].x;
      if (inside >= 0 && inside < patches[k]->width)
        lay(built.grate, c, *patches[k], inside, texture.patches[k].y);
    }
    for (int row = 0; row < texture.height; row++)
      put(built.wall, c, row, built.grate.index[size_t(row) * size_t(texture.width) + size_t(c)]);
  }
  run_on(built.wall, texture.height, laid_out);
  *out = std::move(built);
  return true;
}

}  // namespace ge::gen1
