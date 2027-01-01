// The crosshair row's preview (crosshair_preview.hpp).
//
// ge:summary The crosshair style the menu's row shows, drawn on a plate beside the page
// ge:keywords menu crosshair r_crosshair preview plate crosshair_plate
// ge:skill ui
// ge:test tests/shooters_edge_menu_crosshair_test.cpp
#include "shooters_edge/menu/crosshair_preview.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/menu/crosshair_page.hpp"

namespace shooters_edge::menu {

ge::ui::Rect crosshair_plate(const std::vector<ge::ui::Rect>& rows, size_t focus, int width,
                             int height) {
  const auto w = static_cast<float>(width), h = static_cast<float>(height);
  if (focus >= rows.size() || rows[focus].h <= 0 || width <= 0 || height <= 0) return {};
  float left = w, right = 0;
  for (const ge::ui::Rect& r : rows) {
    if (r.w <= 0 || r.h <= 0) continue;
    left = std::min(left, r.x), right = std::max(right, r.right());
  }
  const float side = 2 * std::round(std::min(w, h) / 11), gap = std::round(h / 25);
  const float level = std::round(rows[focus].y + rows[focus].h / 2 - side / 2);
  const float y = std::clamp(level, gap, std::max(gap, h - side - gap));
  if (right + 2 * gap + side <= w) return {std::round(right + gap), y, side, side};
  if (left - 2 * gap - side >= 0) return {std::round(left - gap - side), y, side, side};
  return {w - side - gap, h - side - gap, side, side};
}

void draw_crosshair_preview(ge::ui::DrawList& list, const ge::ui::Menu& menu,
                            const std::vector<ge::ui::Rect>& rows,
                            const ge::hud::CrosshairSettings* s, std::span<const uint8_t> palette,
                            int width, int height) {
  const ge::ui::Page& page = menu.top();
  const ge::ui::Item* style = page.find(kCrosshairStyleRow);
  if (s == nullptr || style == nullptr || page.focus < 0 || !ge::hud::draws_crosshair_style(*s))
    return;
  auto row = static_cast<size_t>(page.focus);
  const auto style_row = static_cast<size_t>(style - page.items.data());
  if (modern_crosshair_page(page)) {
    if (style->choice == 0) return;  // Off
    if (style_row < rows.size() && rows[style_row].h > 0) row = style_row;
  } else if (row != style_row) {
    return;
  }
  const ge::ui::Rect plate = crosshair_plate(rows, row, width, height);
  if (plate.w <= 0) return;
  // Neither dark nor bright: the light part and the dark edge both show.
  list.rect(plate, ge::ui::hex(0x444b55, 1));
  list.push_clip(plate);
  ge::hud::draw_crosshair_style(list, *s, ge::hud::crosshair_tint(*s, palette, 100),
                                plate.x + plate.w / 2, plate.y + plate.h / 2,
                                static_cast<float>(std::min(width, height)));
  list.pop_clip();
}

}  // namespace shooters_edge::menu
