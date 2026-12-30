// The logo's shapes (shell_logo.hpp).
//
// ge:summary The logo's peak as two convex halves, the name in the engine's condensed type
// ge:keywords logo brand mark wordmark draw_logo draw_mark
// ge:skill ui
// ge:test tests/shooters_edge_loading_page_test.cpp
#include "shooters_edge/menu/shell_logo.hpp"

#include "ui/font.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr const char* kName = "SHOOTER'S EDGE";
// Shares of the letters' size, as the hub sets them.
constexpr float kMark = 1.08f, kGap = 0.4f, kTracking = 0.02f, kCap = 0.7f;

float name_width(float size) {
  return ui::ui_font().advance(kName, size, kTracking * size) - kTracking * size;
}

}  // namespace

void draw_mark(ui::DrawList& dl, ui::Rect r) {
  // The outline (0,1) (.38,0) (.62,0) (1,1) (.72,1) (.5,.45) (.28,1) is concave: two convex halves
  // that overlap a little at the middle, so no seam shows, under one gradient from corner to
  // corner.
  const auto half = [&](bool right) {
    ui::Vec2 pts[] = {{0, 1}, {0.38f, 0}, {0.54f, 0}, {0.54f, 0.35f}, {0.28f, 1}};
    for (ui::Vec2& p : pts) p = {r.x + (right ? 1 - p.x : p.x) * r.w, r.y + p.y * r.h};
    const float left = right ? 0.46f * r.w : 0;  // where the half's own box begins
    dl.polygon(pts, ui::linear(-left, 0, r.w - left, r.h, kShellAccent,
                               ui::lerp(ui::hex(0x000000), kShellAccent, 0.45f)));
  };
  half(false);
  half(true);
}

float logo_width(float size) { return (kMark + kGap) * size + name_width(size); }

void draw_logo(ui::DrawList& dl, float x, float mid, float size) {
  const float left = x - logo_width(size) / 2, mark = kMark * size;
  // The peak stands on the letters' line and rises over them.
  const float base = mid + mark / 2;
  draw_mark(dl, {left, base - mark, mark, mark});
  dl.text(ui::ui_font(), size, left + mark + kGap * size, mid + kCap * size / 2, kName, kShellInk,
          ui::Align::left, kTracking * size);
}

}  // namespace shooters_edge::menu
