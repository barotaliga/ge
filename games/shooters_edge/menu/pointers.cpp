// A game's mouse pointers cut out of its status bar's pictures (pointers.hpp).
//
// ge:summary Cuts a game's bar pictures into the mouse pointers m_pointer offers
// ge:keywords pointer cursor m_pointer cut_pointer load_pointers pointer_at pointer_size
// ge:skill ui
// ge:test tests/shooters_edge_menu_pointers_test.cpp
#include "shooters_edge/menu/pointers.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace shooters_edge::menu {

namespace ui = ge::ui;

ui::PointerArt cut_pointer(const PointerRow& row, ui::Image picture) {
  ui::Image cut = ui::make_image(picture.width, picture.height, {0, 0, 0, 0});
  const auto at = [&](int x, int y) {
    return (static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x)) *
           4;
  };
  const auto keep = [&](int x, int y) {
    const int to_x = row.mirrored ? picture.width - 1 - x : x;
    const int to_y = row.flipped ? picture.height - 1 - y : y;
    std::copy_n(picture.rgba.begin() + static_cast<std::ptrdiff_t>(at(x, y)), 4,
                cut.rgba.begin() + static_cast<std::ptrdiff_t>(at(to_x, to_y)));
  };
  if (row.keep.empty()) {
    for (int y = 0; y < picture.height; y++)
      for (int x = 0; x < picture.width; x++) keep(x, y);
  }
  for (const ui::CellSpan& s : row.keep) {
    if (s.row < 0 || s.row >= picture.height) continue;
    for (int x = std::max(0, s.from); x < std::min(s.to, picture.width); x++) keep(x, s.row);
  }
  ui::PointerArt art;
  art.picture = std::move(cut);
  if (row.tip)
    art.tip = ui::CellPoint{row.mirrored ? picture.width - row.tip->x : row.tip->x,
                            row.flipped ? picture.height - row.tip->y : row.tip->y};
  art.tilt = row.tilt;
  art.brightness = row.brightness;
  return art;
}

std::vector<OfferedPointer> load_pointers(std::span<const PointerRow> rows,
                                          const ReadPicture& read) {
  std::vector<OfferedPointer> out;
  for (const PointerRow& row : rows)
    if (std::optional<ui::Image> picture = read(row.picture); picture && !picture->empty())
      out.push_back({std::string(row.name), cut_pointer(row, std::move(*picture))});
  return out;
}

const OfferedPointer* pointer_at(std::span<const OfferedPointer> offered, int value) {
  if (value <= 0 || offered.empty()) return nullptr;
  return &offered[std::min(static_cast<size_t>(value), offered.size()) - 1];
}

int pointer_size(int height) {
  return std::clamp((height * 54 + 500) / 1000, 24, ui::kMaxPointerSize);
}

}  // namespace shooters_edge::menu
