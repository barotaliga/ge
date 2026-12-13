// The classic menu's picture set as one look holds it (classic_art.hpp): its pictures found by
// name, the setup page's figure dressed in a player's colours, the palette's colours, carved
// letters toned down; a pack's pictures coloured by its palette.
//
// ge:summary The classic menu's pictures: find, the dressed figure, palette colours, toned letters
// ge:keywords menu classic pictures palette colour toned player-figure find
// ge:skill ui vfs
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/classic_art.hpp"

#include <algorithm>
#include <cmath>

#include "ui/raster.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;
namespace vfs = ge::vfs;

ui::Image palette_picture(const vfs::IndexedPicture& p, std::span<const uint8_t> palette,
                          int clear) {
  ui::Image img;
  img.width = p.width;
  img.height = p.height;
  img.rgba.resize(static_cast<size_t>(p.width) * static_cast<size_t>(p.height) * 4);
  for (size_t i = 0; i < p.indices.size(); i++) {
    const uint8_t k = p.indices[i];
    uint8_t* px = &img.rgba[i * 4];
    const size_t at = size_t{k} * 3;
    px[0] = palette[at];
    px[1] = palette[at + 1];
    px[2] = palette[at + 2];
    px[3] = k == clear ? 0 : 255;
  }
  return img;
}

const std::map<char, ui::Image>& toned(const std::map<char, ui::Image>& set, Tone tone) {
  if (tone == Tone::full || set.empty()) return set;
  // Kept by the set's address and tone, made again when its first letter's pixels moved (the
  // letters cut again).
  struct Kept {
    const void* pixels = nullptr;
    std::map<char, ui::Image> letters;
  };
  static std::map<std::pair<const void*, Tone>, Kept> kept;
  Kept& k = kept[{&set, tone}];
  const void* pixels = set.begin()->second.rgba.data();
  if (k.pixels == pixels && k.letters.size() == set.size()) return k.letters;
  k.pixels = pixels;
  k.letters.clear();
  const float keep = tone == Tone::half ? 0.5f : 0.0f;  // the colour's share kept
  for (const auto& [ch, img] : set) {
    ui::Image out = img;
    for (size_t i = 0; i + 3 < out.rgba.size(); i += 4) {
      const float luma =
          0.2126f * out.rgba[i] + 0.7152f * out.rgba[i + 1] + 0.0722f * out.rgba[i + 2];
      for (size_t c = 0; c < 3; ++c) {
        const float v = luma + keep * (static_cast<float>(out.rgba[i + c]) - luma);
        out.rgba[i + c] = static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 255.0f)));
      }
    }
    k.letters.emplace(ch, std::move(out));
  }
  return k.letters;
}

const ui::Image* ClassicArt::find(std::string_view name) const {
  const auto it = pictures.find(name);
  return it == pictures.end() ? nullptr : &it->second;
}

const ui::Image* ClassicArt::player_in(int top, int bottom) const {
  if (player_indices.empty()) return nullptr;
  top = std::clamp(top, 0, 13);
  bottom = std::clamp(bottom, 0, 13);
  if (player_colours == top * 16 + bottom) return &player_dressed;
  vfs::IndexedPicture p;
  p.width = player_width;
  p.height = player_height;
  p.indices = player_indices;
  // A range of 16 laid over a palette row: a row from 128 up runs bright to dark the other way.
  const auto row = [](int k, int from, int colour) {
    const int start = colour * 16, step = k - from;
    return start < 128 ? start + step : start + 15 - step;
  };
  for (uint8_t& k : p.indices) {
    if (k >= 16 && k < 32)
      k = static_cast<uint8_t>(row(k, 16, top));
    else if (k >= 96 && k < 112)
      k = static_cast<uint8_t>(row(k, 96, bottom));
  }
  const uint64_t revision = player_dressed.revision + 1;  // a GPU copy is uploaded again
  player_dressed =
      ui::scaled_nearest(palette_picture(p, palette, 255), std::max(1, static_cast<int>(density)));
  player_dressed.revision = revision;
  player_colours = top * 16 + bottom;
  return &player_dressed;
}

ui::Color ClassicArt::colour(int index) const {
  const size_t at = static_cast<size_t>(std::clamp(index, 0, 255)) * 3;
  return {static_cast<float>(palette[at]) / 255, static_cast<float>(palette[at + 1]) / 255,
          static_cast<float>(palette[at + 2]) / 255, 1};
}

}  // namespace shooters_edge::menu
