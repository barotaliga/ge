// The crosshair element's content each frame, from the engine's settings and the HUD set.
//
// ge:summary Shooter's Edge's crosshair element filled from the engine's settings and the set
// ge:keywords crosshair fill_crosshair
// ge:skill ui
// ge:test tests/shooters_edge_hud_test.cpp
#include "shooters_edge/hud/crosshair.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::hud {

namespace {

// Two clear pixels a side: its middle is the screen's, between two pixels.
const ge::ui::Image& clear_mark() {
  static const ge::ui::Image image = ge::ui::make_image(2, 2, {0, 0, 0, 0});
  return image;
}

}  // namespace

void fill_crosshair(ge::hud::Content& c, const ge::hud::CrosshairSettings& s, const HudArt& art,
                    bool dead, int health) {
  c.shift_x = static_cast<float>(s.offset[0]);
  c.shift_y = static_cast<float>(s.offset[1]);
  if (ge::hud::draws_crosshair_style(s)) {
    c.image = &clear_mark();
    c.density = 1;
    c.color = ge::hud::crosshair_tint(s, art.palette, health);
    c.on = c.on && !dead && s.mark != 0 && s.alpha > 0;
    return;
  }
  bool shown = false;
  const ge::hud::Picture p = ge::hud::crosshair_picture(
      s, art.crosshair, art.crosshair_density > 0 ? art.crosshair_density : art.density,
      art.palette, &shown, health);
  c.image = p.image;
  c.density = p.density;
  c.color = p.tint;
  c.on = c.on && !dead && shown;
}

bool styled_crosshair(const ge::hud::Content& c) { return c.image == &clear_mark(); }

void draw_placed_crosshair(ge::ui::DrawList& dl, const ge::hud::CrosshairSettings& s,
                           ge::ui::Color tint, const ge::ui::Rect& where, int width, int height) {
  const float mid_x = static_cast<float>(width) / 2, mid_y = static_cast<float>(height) / 2;
  const float x = mid_x + std::round(where.x + where.w / 2 - mid_x);
  const float y = mid_y + std::round(where.y + where.h / 2 - mid_y);
  ge::hud::draw_crosshair_style(dl, s, tint, x, y, static_cast<float>(std::min(width, height)));
}

}  // namespace shooters_edge::hud
