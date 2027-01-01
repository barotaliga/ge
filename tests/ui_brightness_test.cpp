// engine/ui/brightness.hpp: the picture's marks are faintest first and every colour goes through
// the game's tone; a menu row shows it beside the column while it has the focus and moves with the
// slider; a row the look holds is dimmed and says why.
//
// ge:summary Tests for the brightness test picture and the menu row that shows it
// ge:keywords test ui brightness gamma test-picture near-black near-white held
// ge:skill ui testing
#include <cmath>

#include "check.hpp"
#include "ui/brightness.hpp"
#include "ui/menu_view.hpp"
#include "ui/raster.hpp"

namespace {

using namespace ge::ui;

Image drawn(const BrightnessTone& tone) {
  DrawList dl;
  dl.begin(320, 180);
  draw_brightness(dl, {0, 0, 320, 180}, tone);
  Image img = make_image(320, 180, hex(0x336699));
  render(dl, img);
  return img;
}

int at(const Image& img, int x, int y) {
  return img
      .rgba[(static_cast<size_t>(y) * static_cast<size_t>(img.width) + static_cast<size_t>(x)) * 4];
}

// The middles of the marks: each side is half the width, four marks to a side.
int mark(const Image& img, int i) { return at(img, 20 + i * 40, 28); }

TEST(the_marks_stand_out_more_and_more) {
  const Image img = drawn({});
  CHECK(at(img, 1, 1) == 0 && at(img, 318, 1) == 255);
  int before = 0;
  for (int i = 0; i < 4; ++i) {
    CHECK(mark(img, i) == std::lround(kBlackMarks[static_cast<size_t>(i)] * 255));
    CHECK(mark(img, i) > before);
    before = mark(img, i);
  }
  before = 255;
  for (int i = 0; i < 4; ++i) {
    CHECK(mark(img, 4 + i) < before);
    before = mark(img, 4 + i);
  }
}

TEST(the_games_tone_moves_every_mark_and_leaves_black_and_white) {
  const Image as_is = drawn({});
  const Image lighter = drawn([](float rgb[3]) {
    for (int c = 0; c < 3; ++c) rgb[c] = std::sqrt(rgb[c]);
  });
  CHECK(at(lighter, 1, 1) == 0 && at(lighter, 318, 1) == 255);
  for (int i = 0; i < 8; ++i) CHECK(mark(lighter, i) > mark(as_is, i));
}

TEST(a_row_shows_the_picture_while_it_has_the_focus_and_moves_with_its_slider) {
  Menu m;
  double gamma = 1;
  Item slider{.id = "bright",
              .text = "BRIGHTNESS",
              .kind = ItemKind::slider,
              .value = 1,
              .min = 0.5,
              .max = 3,
              .step = 0.1};
  brightness_row(slider, [&gamma](float rgb[3]) {
    for (int c = 0; c < 3; ++c) rgb[c] = static_cast<float>(std::pow(rgb[c], 1 / gamma));
  });
  m.add_page("video").items = {slider, {.id = "back", .text = "BACK", .kind = ItemKind::back}};
  m.input({});
  const MenuStyle st;
  const MenuLayout L = layout_menu(m, 1280, 720, st);
  CHECK(L.preview.w > 100 && L.preview.h > 100);
  const auto picture = [&] {
    MenuView view;
    view.settle(m, L);
    DrawList dl;
    dl.begin(1280, 720);
    view.draw(dl, m, L, st);
    Image img = make_image(1280, 720, hex(0x336699));
    render(dl, img);
    return img;
  };
  const Rect r = contain_rect(slider.paints_aspect, L.preview);
  const int x = static_cast<int>(r.x + r.w / 16), y = static_cast<int>(r.y + r.h * 0.16f);
  const Image first = picture();
  CHECK(at(first, x, y) == std::lround(kBlackMarks[0] * 255));
  gamma = 2;
  CHECK(at(picture(), x, y) > at(first, x, y) + 20);
  m.focus("back");
  CHECK(at(picture(), x, y) == 0x33);  // no picture: the ground behind the menu
}

TEST(a_held_row_is_dimmed_with_its_reason) {
  Item row{.id = "bright", .text = "BRIGHTNESS", .kind = ItemKind::slider};
  brightness_row(row, {}, "CLASSIC");
  CHECK(row.disabled && !row.stop());
  CHECK(item_value(row) == "CLASSIC");
  brightness_row(row, {});
  CHECK(!row.disabled && row.stop() && row.why.empty());
  CHECK(row.hint == kBrightnessLine);
}

}  // namespace
