// engine/hud/crosshair_styles: on an even-sided screen every style is its own mirror image left to
// right, lands on the middle and reaches the full tint, at 1080 and at 2160 lines; the straight
// strokes are whole pixels (nothing in between); style 0 draws nothing; the size and the alpha act.
//
// ge:summary Tests the ten crosshair styles: symmetry, the full tint, whole pixels, size, alpha
// ge:keywords test crosshair r_crosshair crosshair-style reticle symmetry pixel-exact
// ge:skill ui testing
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>

#include "check.hpp"
#include "hud/crosshair.hpp"
#include "ui/raster.hpp"

namespace gh = ge::hud;
namespace ui = ge::ui;

namespace {

constexpr int kSide = 160;  // the middle of the screen, enough for the widest style at 2160 lines

// The style alone over mid grey, as a screen of `lines` lines draws it.
ui::Image shot(const gh::CrosshairSettings& s, float lines, ui::Color tint = {1, 1, 1, 1}) {
  ui::DrawList dl;
  dl.begin(kSide, kSide);
  gh::draw_crosshair_style(dl, s, tint, kSide / 2.0f, kSide / 2.0f, lines);
  ui::Image img = ui::make_image(kSide, kSide, {0.5f, 0.5f, 0.5f, 1});
  ui::render(dl, img);
  return img;
}

const uint8_t* pixel(const ui::Image& img, int x, int y) {
  return &img.rgba[(static_cast<size_t>(y) * kSide + static_cast<size_t>(x)) * 4];
}

// The pixels that are not the bare grey, and how far from the middle the farthest column is.
struct Reach {
  int count = 0, columns = 0, brightest = 0;
};
Reach reach(const ui::Image& img) {
  const int bare = pixel(img, 0, 0)[0];
  Reach r;
  for (int y = 0; y < kSide; ++y)
    for (int x = 0; x < kSide; ++x) {
      const int v = pixel(img, x, y)[0];
      r.brightest = std::max(r.brightest, v);
      if (v == bare) continue;
      ++r.count;
      r.columns = std::max(r.columns, x >= kSide / 2 ? x - kSide / 2 + 1 : kSide / 2 - x);
    }
  return r;
}

}  // namespace

TEST(every_style_mirrors_and_reaches_the_tint) {
  for (const float lines : {1080.0f, 2160.0f})
    for (int32_t style = 1; style <= gh::kCrosshairStyles; ++style) {
      gh::CrosshairSettings s;
      s.style = style;
      const ui::Image img = shot(s, lines);
      int uneven = 0;
      for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide / 2; ++x)
          uneven =
              std::max(uneven, std::abs(pixel(img, x, y)[0] - pixel(img, kSide - 1 - x, y)[0]));
      const Reach r = reach(img);
      if (uneven > 1 || r.brightest < 250 || r.count == 0 || r.columns >= kSide / 2)
        std::printf("style %d at %g lines: mirror off by %d, brightest %d, %d pixels, %d columns\n",
                    style, static_cast<double>(lines), uneven, r.brightest, r.count, r.columns);
      CHECK(uneven <= 1 && r.brightest >= 250);
      CHECK(r.count > 0 && r.columns < kSide / 2);
      CHECK(!gh::crosshair_style_name(style).empty());
    }
  CHECK(gh::crosshair_style_name(0).empty());
  CHECK(gh::crosshair_style_name(gh::kCrosshairStyles + 1).empty());
}

TEST(straight_strokes_are_whole_pixels) {
  for (const float lines : {720.0f, 1080.0f, 1440.0f, 2160.0f})
    for (const int32_t style : {2, 4}) {
      gh::CrosshairSettings s;
      s.style = style;
      const ui::Image img = shot(s, lines);
      std::set<int> levels;  // the grey, the rim over it, the tint: no soft edge between
      for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) levels.insert(pixel(img, x, y)[0]);
      CHECK(levels.size() == 3);
    }
}

TEST(style_0_draws_nothing_and_size_alpha_and_tint_act) {
  gh::CrosshairSettings s;
  CHECK(reach(shot(s, 1080)).count == 0);
  s.style = 2;
  const Reach one = reach(shot(s, 1080));
  s.size = 2;
  CHECK(reach(shot(s, 1080)).columns > one.columns);
  s.size = 1;
  s.alpha = 0.5;
  CHECK(reach(shot(s, 1080)).brightest < one.brightest);
  s.alpha = 0;
  CHECK(reach(shot(s, 1080)).count == 0);
  s.alpha = 1;
  const ui::Image green = shot(s, 1080, {0, 1, 0, 1});
  const uint8_t* lit = pixel(green, kSide / 2 + 6, kSide / 2);  // inside the right stroke
  CHECK(lit[0] == 0 && lit[1] == 255 && lit[2] == 0);
}
