// The loading screen drawn (loading_page.hpp).
//
// ge:summary The loading screen's layout, its bar and the bar's easing
// ge:keywords loading-screen progress bar logo draw_loading_page LoadingBar
// ge:skill ui
// ge:test tests/shooters_edge_loading_page_test.cpp
#include "shooters_edge/menu/loading_page.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/menu/shell_logo.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

// At a 720 px tall screen; a narrow one shrinks them to fit.
constexpr float kLogo = 76, kBarWide = 470, kBarTall = 6, kGame = 28, kWords = 22;
constexpr float kMargin = 28;

}  // namespace

void LoadingBar::step(float done, double dt) {
  done = std::clamp(done, 0.0f, 1.0f);
  if (done <= shown) return;
  // Most of the way in a fifth of a second: smooth, and never far behind the work.
  shown += (done - shown) * static_cast<float>(1 - std::exp(-std::max(0.0, dt) * 12));
}

void draw_loading_page(ui::DrawList& dl, const LoadingWork& work, float shown,
                       const ui::Image* plate, int w, int h) {
  const auto fw = static_cast<float>(w), fh = static_cast<float>(h);
  dl.rect({0, 0, fw, fh}, ui::hex(0x17181a));
  if (plate != nullptr && !plate->empty()) {
    ui::Box b;
    b.rect = {0, 0, fw, fh};
    b.image = plate;
    b.uv = ui::fit_uv(*plate, fw, fh, ui::Fit::cover);
    b.feather = 0;
    dl.box(b);
  }
  const float natural = std::max(logo_width(kLogo), kBarWide);
  const float s = std::min(fh / 720, (fw - 2 * kMargin) / natural);
  const float mid = std::round(fw / 2), y = std::round(fh * 0.43f);
  // A soft shade behind it all, so the letters never fight the plate.
  const ui::Stop shade[] = {{0, ui::hex(0x000000, 0.45f)}, {1, ui::hex(0x000000, 0)}};
  ui::Box dark;
  dark.rect = {0, 0, fw, fh};
  dark.fill = ui::radial(mid, y + 40 * s, 520 * s, shade, 2, 0.42f);
  dark.feather = 0;
  dl.box(dark);
  draw_logo(dl, mid, y, kLogo * s);

  const float bw = std::round(kBarWide * s), bh = std::max(3.0f, std::round(kBarTall * s));
  const float bx = std::round(mid - bw / 2), by = std::round(y + 118 * s);
  if (!work.game.empty())
    dl.text(ui::ui_font(), kGame * s, mid, by - 26 * s, work.game, kShellInk, ui::Align::center,
            0.04f * kGame * s);
  dl.rect({bx, by, bw, bh}, ui::hex(0x000000, 0.6f), bh / 2);
  dl.rect({bx, by, bw, bh}, ui::hex(0xffffff, 0.16f), bh / 2);
  shown = std::clamp(shown, 0.0f, 1.0f);
  if (shown > 0) {
    const float full = std::max(bh, bw * shown);
    ui::Box glow;
    glow.rect = {bx, by, full, bh};
    glow.radius = bh / 2;
    glow.fill = ui::solid(ui::with_alpha(kShellAccent, 0.35f));
    glow.feather = 14 * s;
    glow.blend = ui::Blend::add;
    dl.box(glow);
    ui::Box fill;
    fill.rect = {bx, by, full, bh};
    fill.radius = bh / 2;
    fill.fill = ui::linear(0, 0, full, 0, ui::hex(0xd9561c), ui::hex(0xffa35c));
    dl.box(fill);
  }
  dl.text(ui::ui_font(ui::Weight::medium), kWords * s, bx, by + 36 * s, work.what, kShellDim);
  dl.text(ui::ui_font(ui::Weight::medium), kWords * s, bx + bw, by + 36 * s,
          std::to_string(static_cast<int>(shown * 100 + 0.5f)) + "%", kShellDim, ui::Align::right);
}

}  // namespace shooters_edge::menu
