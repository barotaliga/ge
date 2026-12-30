// The letters and the board's pictures grown (smooth.hpp), and the files they are kept in.
//
// ge:summary A skin's coarse letters and board pictures grown and packed: each cell in its own rim
// ge:keywords hub grow_skin grown_letters grown_picture coarse_letters cell rim packed png
// ge:skill net
// ge:test tests/hub_skin_test.cpp
#include "hub/smooth.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <system_error>
#include <utility>

#include "blueprint/picture.hpp"
#include "core/read_file.hpp"
#include "hub/skin.hpp"
#include "lab/png.hpp"

namespace ge::hub {
namespace {

constexpr int kDrawnAs = 1;  // raised when the drawing changes, so that no older file is read
constexpr int kRim = 2;      // texels round each cell while it grows, its own edge carried on

CardPicture grown(const CardPicture& p) {
  blueprint::PictureOptions o;
  o.grow.scale = kSkinGrow;
  o.grow.relief = 0;
  o.grow.drawn = true;
  o.tiles_x = o.tiles_y = false;
  o.cut = true;
  blueprint::MapSet maps = blueprint::grow_picture(p.rgba, p.width, p.height, o);
  // The colour carried under what is seen through is let go: nobody sees it, and it packs badly.
  for (size_t i = 0; i + 3 < maps.colour.size(); i += 4)
    if (maps.colour[i + 3] == 0) maps.colour[i] = maps.colour[i + 1] = maps.colour[i + 2] = 0;
  return {maps.w, maps.h, std::move(maps.colour)};
}

bool whole(const CardPicture& p) {
  return p.width > 0 && p.height > 0 && p.rgba.size() == size_t(p.width) * size_t(p.height) * 4;
}

// `from` drawn again, in its place, and its PNG file.
std::vector<uint8_t> kept_or_grown(CardPicture& from, bool sheet, const std::string& kept) {
  if (!whole(from)) return {};
  char name[48];
  std::snprintf(name, sizeof name, "%c%d-%dx%d-%016llx.png", sheet ? 'l' : 'p', kDrawnAs,
                from.width, from.height,
                static_cast<unsigned long long>(blueprint::map_digest(from.rgba)));
  const std::string path = (std::filesystem::path(kept) / name).string();
  std::vector<uint8_t> file;
  if (!kept.empty() && core::read_file(path, file)) {
    if (auto had = lab::decode_png(file);
        had && had->width > from.width && had->height > from.height) {
      from = {had->width, had->height, std::move(had->rgba)};
      return file;
    }
  }
  from = sheet ? grown_letters(from) : grown_picture(from);
  file = lab::encode_png_rgba(from.width, from.height, from.rgba);
  if (!kept.empty()) {
    std::error_code ec;
    std::filesystem::create_directories(kept, ec);
    if (!lab::write_file(path, file))
      std::fprintf(stderr, "hub: the finer letters %s were not kept; next: check --stills=\n",
                   path.c_str());
  }
  return file;
}

}  // namespace

CardPicture grown_picture(const CardPicture& picture) {
  return whole(picture) ? grown(picture) : picture;
}

CardPicture grown_letters(const CardPicture& sheet) {
  if (!whole(sheet) || sheet.width % 16 != 0 || sheet.height % 16 != 0) return sheet;
  const int cw = sheet.width / 16, ch = sheet.height / 16;
  const int ow = cw + 2 * kRim, oh = ch + 2 * kRim;
  CardPicture apart{ow * 16, oh * 16, std::vector<uint8_t>(size_t(ow) * size_t(oh) * 256 * 4)};
  for (int y = 0; y < apart.height; y++) {
    const int sy = y / oh * ch + std::clamp(y % oh - kRim, 0, ch - 1);
    for (int x = 0; x < apart.width; x++) {
      const int sx = x / ow * cw + std::clamp(x % ow - kRim, 0, cw - 1);
      std::memcpy(&apart.rgba[size_t(y * apart.width + x) * 4],
                  &sheet.rgba[size_t(sy * sheet.width + sx) * 4], 4);
    }
  }
  return grown(apart);
}

bool coarse_letters(const GameSkin& skin) {
  return !skin.smooth && !skin.grown && skin.letters.width >= 16 && skin.letters.width % 16 == 0 &&
         skin.letters.height == skin.letters.width && skin.letters.width / 16 < kCoarseCell;
}

void grow_skin(GameSkin& skin, const std::string& kept) {
  // A picture as large as the letters is a second sheet of them (BoardItem::sheet).
  const int size = skin.letters.width;
  for (auto& [name, picture] : skin.pictures)
    skin.files["p/" + name + ".png"] =
        kept_or_grown(picture, picture.width == size && picture.height == size, kept);
  skin.files["letters.png"] = kept_or_grown(skin.letters, true, kept);
  skin.pitch = float(size / 16 + 2 * kRim) / float(size / 16);
  skin.grown = true;
}

}  // namespace ge::hub
