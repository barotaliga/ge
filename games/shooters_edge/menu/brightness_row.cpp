// The Brightness row's test picture (brightness_row.hpp).
//
// ge:summary The brightness test picture given to its row and stood beside the page
// ge:keywords menu brightness gamma test-picture brightness_place room-beside-rows
// ge:skill ui
// ge:test tests/shooters_edge_menu_brightness_test.cpp
#include "shooters_edge/menu/brightness_row.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include "ui/brightness.hpp"

namespace shooters_edge::menu {

namespace {

constexpr std::array<std::string_view, 3> kRows = {"gamma", "vid_gamma", "r_gamma"};
constexpr float kAspect = 16.0f / 9.0f;
constexpr float kMost = 0.4f, kLeast = 0.12f;  // its height, of the window's

bool brightness_id(std::string_view id) { return std::ranges::find(kRows, id) != kRows.end(); }

// A page of the game's own under `vid_classic`; the modern menu's pages are ours in every look.
bool as_first_drawn(const Host& host) {
  if (table_of(host).modern_tree) return false;
  const ge::console::Cvar* mode =
      host.console != nullptr ? host.console->cvars().find("vid_classic") : nullptr;
  return mode != nullptr && mode->value != "0";
}

}  // namespace

void dress_brightness(ge::ui::Menu& menu, const Host& host) {
  for (ge::ui::Item& row : menu.top().items) {
    if (row.kind != ge::ui::ItemKind::slider || !brightness_id(row.id)) continue;
    if (!host.tone || row.disabled || as_first_drawn(host))  // held: the row says by whom
      row.paints = {};
    else
      ge::ui::brightness_row(row, host.tone);
  }
}

ge::ui::Rect brightness_place(const std::vector<ge::ui::Rect>& rows, size_t focus, int width,
                              int height) {
  const auto w = static_cast<float>(width), h = static_cast<float>(height);
  if (focus >= rows.size() || rows[focus].h <= 0 || width <= 0 || height <= 0) return {};
  float left = w, right = 0;
  for (const ge::ui::Rect& r : rows) {
    if (r.w <= 0 || r.h <= 0) continue;
    left = std::min(left, r.x), right = std::max(right, r.right());
  }
  const float gap = std::round(h / 30);
  const auto fit = [&](float room_w, float room_h) {
    return std::floor(std::min({room_w / kAspect, room_h, kMost * h}));
  };
  const float after = w - right - 2 * gap, before = left - 2 * gap;
  if (const float tall = fit(std::max(after, before), h - 2 * gap); tall >= kLeast * h) {
    const float wide = std::floor(tall * kAspect);
    const float level = std::round(rows[focus].y + rows[focus].h / 2 - tall / 2);
    const float y = std::clamp(level, gap, std::max(gap, h - tall - gap));
    const float x = after >= before ? right + gap : left - gap - wide;
    return {std::round(x), y, wide, tall};
  }
  // A page as wide as the window: in the rows' own right end, under the slider and the next one,
  // where the values are short.
  const float x = std::round(0.77f * w), edge = std::round(gap / 2);
  const size_t next = focus + 1 < rows.size() && rows[focus + 1].h > 0 ? focus + 1 : focus;
  const float y = std::round(rows[next].bottom() + edge);
  const float wide = w - x - edge, tall = std::floor(wide / kAspect);
  return y + tall <= h - gap ? ge::ui::Rect{x, y, wide, tall} : ge::ui::Rect{};
}

void draw_brightness_picture(ge::ui::DrawList& list, const ge::ui::Menu& menu,
                             const std::vector<ge::ui::Rect>& rows, int width, int height) {
  const ge::ui::Item* row = menu.focused();
  if (row == nullptr || !row->paints || !brightness_id(row->id)) return;
  const ge::ui::Rect place =
      brightness_place(rows, static_cast<size_t>(menu.top().focus), width, height);
  if (place.w > 0) row->paints(list, place, 1);
}

}  // namespace shooters_edge::menu
