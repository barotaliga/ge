// The crosshair row's preview (crosshair_preview.hpp).
//
// ge:summary The crosshair style the menu's row shows, drawn on a plate beside the page
// ge:keywords menu crosshair r_crosshair preview plate crosshair_plate
// ge:skill ui
// ge:test tests/shooters_edge_menu_crosshair_test.cpp
#include "shooters_edge/menu/crosshair_preview.hpp"

#include <algorithm>
#include <cmath>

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
  const float side = 2 * std::round(std::min(w, h) / 14), gap = std::round(h / 50);
  const float level = std::round(rows[focus].y + rows[focus].h / 2 - side / 2);
  const float y = std::clamp(level, gap, std::max(gap, h - side - gap));
  if (right + 2 * gap + side <= w) return {std::round(right + gap), y, side, side};
  if (left - 2 * gap - side >= 0) return {std::round(left - gap - side), y, side, side};
  return {w - side - gap, h - side - gap, side, side};
}

void draw_crosshair_preview(ge::ui::DrawList& list, const ge::ui::Menu& menu,
                            const std::vector<ge::ui::Rect>& rows,
                            const ge::hud::CrosshairSettings* s, int width, int height) {
  const ge::ui::Page& page = menu.top();
  if (s == nullptr || page.focus < 0 || static_cast<size_t>(page.focus) >= page.items.size() ||
      page.items[static_cast<size_t>(page.focus)].id != kCrosshairStyleRow ||
      !ge::hud::draws_crosshair_style(*s))
    return;
  const ge::ui::Rect plate = crosshair_plate(rows, static_cast<size_t>(page.focus), width, height);
  if (plate.w <= 0) return;
  list.rect(plate, ge::ui::hex(0x24272c, 0.92f));
  ge::hud::draw_crosshair_style(list, *s, ge::hud::crosshair_tint(*s, {}, 100),
                                plate.x + plate.w / 2, plate.y + plate.h / 2,
                                static_cast<float>(std::min(width, height)));
}

}  // namespace shooters_edge::menu
