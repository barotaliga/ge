// The 640 x 480 field on a screen (kits/gen3/screen_field.hpp): stretched, held in shape to a side
// on a wide screen, split or kept together on a tall one, and a square thing about its centre.
//
// ge:summary Tests the 640 x 480 field on wide, tall and 4:3 screens, stretched and in shape
// ge:keywords test gen3 screen-field widescreen tall-screen keep_shape square
// ge:skill gen3 ui testing
#include "gen3/screen_field.hpp"

#include <cmath>

#include "check.hpp"

namespace {

namespace gn = ge::gen3;
using Side = gn::FieldSide;

bool is(const ge::ui::Rect& r, float x, float y, float w, float h) {
  const auto near = [](float a, float b) { return std::fabs(a - b) < 1e-2F; };
  return near(r.x, x) && near(r.y, y) && near(r.w, w) && near(r.h, h);
}

}  // namespace

TEST(a_field_stretched_goes_each_way_by_its_own_factor) {
  const gn::ScreenField f{1280, 480, false};
  CHECK(is(f.place({10, 10, 20, 20}, Side::right), 20, 10, 40, 20));
  // A square thing keeps its shape about its centre, by the height's scale.
  CHECK(is(f.square(f.fit({10, 10, 20, 20}), {10, 10, 20, 20}), 30, 10, 20, 20));
}

TEST(a_wide_screen_holds_each_thing_to_its_side) {
  const gn::ScreenField f{1920, 960};  // the field takes 1280 of it
  const ge::ui::Rect r{600, 100, 40, 40};
  CHECK(is(f.place(r, Side::left), 1200, 200, 80, 80));
  CHECK(is(f.place(r, Side::middle), 1520, 200, 80, 80));
  CHECK(is(f.place(r, Side::right), 1840, 200, 80, 80));  // its edge on the screen's
  // What fills the field's width fills the screen's; a line of text as wide does not.
  const ge::ui::Rect band{0, 0, 640, 60};
  CHECK(is(f.place(band, Side::middle, true), 0, 0, 1920, 120));
  CHECK(is(f.place(band, Side::middle), 320, 0, 1280, 120));
}

TEST(a_tall_screen_splits_a_hud_and_keeps_a_page_together) {
  gn::ScreenField f{640, 960};
  const ge::ui::Rect top{0, 20, 100, 20}, low{0, 440, 100, 20}, whole{0, 0, 640, 480};
  CHECK(is(f.place(top), 0, 20, 100, 20));
  CHECK(is(f.place(low), 0, 920, 100, 20));
  CHECK(is(f.place(whole, Side::middle, true), 0, 0, 640, 960));
  f.split_tall = false;
  CHECK(is(f.place(top), 0, 260, 100, 20));
  CHECK(is(f.place(low), 0, 680, 100, 20));
}

TEST(a_page_s_bands_stay_with_it_and_its_backdrop_fills_the_screen) {
  gn::ScreenField f{1920, 960};
  f.split_tall = false;
  CHECK(is(f.place({0, 100, 640, 60}, Side::middle, true), 320, 200, 1280, 120));
  CHECK(is(f.place({0, 0, 640, 480}, Side::middle, true), 0, 0, 1920, 960));
}

TEST(a_4_to_3_screen_is_the_same_every_way) {
  for (const bool shape : {false, true}) {
    const gn::ScreenField f{1024, 768, shape};
    CHECK(is(f.place({64, 48, 10, 10}, Side::right), 102.4F, 76.8F, 16, 16));
  }
}
