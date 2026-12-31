// Shooter's Edge's loading screen (games/shooters_edge/menu/loading_page.hpp, shell_plate.hpp and
// client/window/loading_screen.hpp): the bar moves with the work and never back, a start's steps
// and its first map share one bar, the page ends when nothing is coming, the logo and the words fit
// every screen, and the plate is a picture, the same each time.
//
// ge:summary Tests the loading screen: the bar, a start's run of it, the page's fit, the plate
// ge:keywords test shooters-edge loading-screen progress bar logo plate console-background
// ge:skill ui shooter testing
#include <algorithm>
#include <string>

#include "check.hpp"
#include "shooters_edge/client/window/loading_screen.hpp"
#include "shooters_edge/menu/loading_page.hpp"
#include "shooters_edge/menu/shell_plate.hpp"
#include "ui/raster.hpp"

namespace cl = shooters_edge::client;
namespace sm = shooters_edge::menu;
namespace ui = ge::ui;

TEST(the_bar_follows_the_work_and_never_goes_back) {
  sm::LoadingBar bar;
  bar.step(0.5f, 0.016);
  CHECK(bar.shown > 0 && bar.shown < 0.5f);
  for (int i = 0; i < 120; ++i) bar.step(0.5f, 0.016);
  CHECK(bar.shown > 0.49f && bar.shown <= 0.5f);
  const float at = bar.shown;
  bar.step(0.2f, 0.016);
  CHECK(bar.shown == at);
}

TEST(a_start_and_its_first_map_are_one_run_of_the_bar) {
  cl::LoadingScreen s;
  cl::loading_begin(s, "Quake II");
  cl::loading_step(s, "Loading the weapons", 0.5f);
  CHECK(cl::loading_frame(s, nullptr, "", 0));
  CHECK(s.bar.shown == cl::kStepsShare * 0.5f);  // at once: the next frame may be seconds away
  CHECK(s.work.game == "Quake II" && s.work.what == "Loading the weapons");
  const sm::LoadingWork map{"", "Loading base1", 0.0f};
  CHECK(cl::loading_frame(s, &map, "Quake II", 0.016));
  CHECK(s.bar.shown > cl::kStepsShare * 0.5f && s.work.done == cl::kStepsShare);
  cl::loading_end(s);
  // A later map: a run of its own, from the start of the bar.
  CHECK(cl::loading_frame(s, &map, "Quake II", 0.016));
  CHECK(s.bar.shown == 0 && s.work.done == 0);
  CHECK(!cl::loading_frame(s, nullptr, "", 0.016));
}

TEST(a_map_asked_for_over_another_starts_the_bar_again) {
  cl::LoadingScreen s;
  sm::LoadingWork map{"", "Building e1m1", 0.9f};
  for (int i = 0; i < 200; ++i) cl::loading_frame(s, &map, "Quake", 0.016);
  CHECK(s.bar.shown > 0.85f);
  map = {"", "Opening e1m2", 0.0f};
  CHECK(cl::loading_frame(s, &map, "Quake", 0.016));
  CHECK(s.bar.shown == 0 && s.work.what == "Opening e1m2");
}

TEST(a_start_with_nothing_coming_lets_the_screen_go) {
  cl::LoadingScreen s;
  cl::loading_begin(s, "Quake");
  CHECK(cl::loading_frame(s, nullptr, "", 5));  // the frame after a long step is not idle time
  int frames = 0;
  while (cl::loading_frame(s, nullptr, "", 0.1) && frames < 100) ++frames;
  CHECK(frames > 5 && frames < 20);
  CHECK(!s.up);
}

TEST(the_page_fits_wide_and_tall_screens) {
  for (const auto& [w, h] : {std::pair{640, 360}, std::pair{960, 540}, std::pair{390, 844}}) {
    ui::DrawList dl;
    dl.begin(w, h);
    sm::draw_loading_page(dl, {"Return to a Long Name", "Loading a_map_with_a_name", 0.6f}, 0.6f,
                          nullptr, w, h);
    ui::Image img = ui::make_image(w, h, ui::hex(0x000000));
    ui::render(dl, img);
    // Letters and the logo are the only bright pixels: none in the outer margin.
    int left = w, right = 0, orange = 0;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const uint8_t* p = &img.rgba[(static_cast<size_t>(y) * w + x) * 4];
        if (p[0] > 150) left = std::min(left, x), right = std::max(right, x);
        orange += p[0] > 180 && p[2] < 100;
      }
    CHECK(left > 8 && right < w - 8 && left < right);
    CHECK(orange > 200);
  }
}

TEST(the_plate_is_a_dark_picture_and_the_same_each_time) {
  const ui::Image a = sm::bake_plate(320, 180), b = sm::bake_plate(320, 180);
  CHECK(a.width == 320 && a.height == 180 && a.rgba == b.rgba);
  int low = 255, high = 0;
  for (size_t i = 0; i < a.rgba.size(); i += 4) {
    low = std::min<int>(low, a.rgba[i]);
    high = std::max<int>(high, a.rgba[i]);
  }
  CHECK(low < 25 && high > 70 && high < 170);
}
