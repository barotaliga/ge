// A thing's picture from its own game's packs (thing_picture.hpp).
//
// ge:summary Reads a thing's bar picture from any classic game's packs and fits it into a space
// ge:keywords thing_picture fitted-picture gfx-wad pcx
// ge:skill classic ui
// ge:test tests/shooters_edge_thing_labels_test.cpp
#include "shooters_edge/classic/thing_picture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "assets/pcx.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "vfs/wad.hpp"

namespace ge::classic {

namespace {

constexpr std::string_view kWad = "gfx.wad/";
constexpr std::string_view kPics = "pics/";
constexpr std::string_view kSquare = "square/";
constexpr std::string_view kLit = "_select";  // a picture's lit twin, before its ending
constexpr uint8_t kClear = 255;               // the see-through colour of both games' pictures

std::optional<ui::Image> from_wad(const content::SearchPath& files, std::string_view name) {
  std::vector<uint8_t> palette_store, wad_store;
  const std::span<const uint8_t> palette =
      content::find_file(files, "gfx/palette.lmp", palette_store);
  const std::span<const uint8_t> bytes = content::find_file(files, "gfx.wad", wad_store);
  vfs::Wad wad;
  vfs::IndexedPicture p;
  std::string why;
  if (palette.size() != 768 || bytes.empty() || !vfs::read_wad(bytes, &wad, &why)) return {};
  const vfs::WadEntry* e = vfs::wad_find(wad, name);
  if (e == nullptr || !vfs::read_picture(vfs::wad_lump(bytes, *e), &p, &why)) return {};
  ui::Image out = ui::make_image(p.width, p.height, {0, 0, 0, 0});
  for (size_t i = 0; i < p.indices.size(); i++) {
    const size_t at = size_t{p.indices[i]} * 3;
    for (size_t c = 0; c < 3; c++) out.rgba[i * 4 + c] = palette[at + c];
    out.rgba[i * 4 + 3] = p.indices[i] == kClear ? 0 : 255;
  }
  return out;
}

std::optional<ui::Image> from_pcx(const content::SearchPath& files, const std::string& name) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = content::find_file(files, name, store);
  assets::IndexedImage img;
  std::string why;
  if (bytes.empty() || !assets::decode_pcx(bytes, name, &img, &why) || img.palette.empty())
    return {};
  ui::Image out;
  out.width = img.width;
  out.height = img.height;
  out.rgba = assets::pcx_rgba(img);
  for (size_t i = 0; i < img.indices.size(); i++)
    if (img.indices[i] == kClear) out.rgba[i * 4 + 3] = 0;
  return out;
}

}  // namespace

std::string squared_name(std::string_view name) {
  return name.empty() ? std::string() : std::string(kSquare) + std::string(name);
}

bool thing_picture_name(std::string_view name) {
  return name.starts_with(kSquare) || name.starts_with(kWad) ||
         (name.starts_with(kPics) && name.ends_with(".pcx"));
}

std::optional<ui::Image> thing_picture(const content::SearchPath& files, std::string_view name) {
  if (name.empty()) return {};
  if (name.starts_with(kSquare)) {
    std::optional<ui::Image> inside = thing_picture(files, name.substr(kSquare.size()));
    if (!inside || inside->width == inside->height) return inside;
    const int side = std::max(inside->width, inside->height);
    return fitted(*inside, side, side);
  }
  if (name.starts_with(kWad)) return from_wad(files, name.substr(kWad.size()));
  if (name.ends_with(".pcx")) return from_pcx(files, std::string(name));
  std::optional<assets::Image> read;
  if (const size_t dot = name.rfind('.'); dot != std::string_view::npos)
    read = content::open_picture(files, std::string(name.substr(0, dot)) + std::string(kLit) +
                                            std::string(name.substr(dot)));
  if (!read) read = content::open_picture(files, name);
  if (!read) return {};
  ui::Image out;
  out.width = read->width;
  out.height = read->height;
  out.rgba = std::move(read->rgba);
  return out;
}

ui::Image fitted(const ui::Image& from, int width, int height) {
  ui::Image out = ui::make_image(width, height, {0, 0, 0, 0});
  if (from.empty() || width <= 0 || height <= 0) return out;
  // The drawn part's size: the whole of `from` at the larger scale that fits both ways.
  int w = width, h = std::max(1, from.height * width / from.width);
  if (h > height) h = height, w = std::max(1, from.width * height / from.height);
  w = std::min(w, width);
  const int left = (width - w) / 2, top = (height - h) / 2;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      // The mean of what this pixel covers, each part of it weighed by how solid it is.
      const int x0 = x * from.width / w, y0 = y * from.height / h;
      const int x1 = std::max(x0 + 1, (x + 1) * from.width / w);
      const int y1 = std::max(y0 + 1, (y + 1) * from.height / h);
      int64_t sum[3] = {}, solid = 0, count = 0;
      for (int v = y0; v < y1; v++)
        for (int u = x0; u < x1; u++) {
          const uint8_t* px = &from.rgba[(static_cast<size_t>(v) * static_cast<size_t>(from.width) +
                                          static_cast<size_t>(u)) *
                                         4];
          for (size_t c = 0; c < 3; c++) sum[c] += int64_t{px[c]} * px[3];
          solid += px[3];
          count++;
        }
      uint8_t* to = &out.rgba[(static_cast<size_t>(top + y) * static_cast<size_t>(width) +
                               static_cast<size_t>(left + x)) *
                              4];
      for (size_t c = 0; c < 3; c++)
        to[c] = solid > 0 ? static_cast<uint8_t>((sum[c] + solid / 2) / solid) : uint8_t{0};
      to[3] = static_cast<uint8_t>((solid + count / 2) / count);
    }
  return out;
}

}  // namespace ge::classic
