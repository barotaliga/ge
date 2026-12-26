// The classic menu's picture set as one look holds it (classic_art.hpp): its pictures found by
// name, the setup page's figure dressed in a player's colours, the palette's colours.
//
// ge:summary The classic menu's pictures: find, the dressed figure, palette colours
// ge:keywords menu classic pictures palette colour player-figure find
// ge:skill ui vfs
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/classic_art.hpp"

#include <algorithm>

#include "ui/raster.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;
namespace vfs = ge::vfs;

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
