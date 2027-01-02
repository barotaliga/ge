// A low stage (engine/render/low_stage.hpp): where it lies in a window, whole multiples of a pixel
// that is taller than wide, and the pixel under each of the window's, every one as large as the
// next.
//
// ge:summary Tests for a low stage: the fit by pixel shape, whole multiples, the pixel under one
// ge:keywords test low stage fit_stage stage_pixel integer-scale pixel-aspect doubled
// ge:skill render testing
#include <cstdint>
#include <map>
#include <string>

#include "check.hpp"
#include "render/low_stage.hpp"

using namespace ge::render;

TEST(a_stage_fills_the_window_by_its_pixels_shape) {
  StageShape s;  // 320 x 200
  s.pixel = 1.2;
  const StageRect full = fit_stage(s, 2000, 1500);
  CHECK(full.x == 0 && full.y == 0 && full.w == 2000 && full.h == 1500);
  const StageRect wide = fit_stage(s, 2100, 900);  // four to three in the middle
  CHECK(wide.w == 1200 && wide.h == 900 && wide.x == 450 && wide.y == 0);
  s.pixel = 1;
  const StageRect square = fit_stage(s, 960, 720);
  CHECK(square.w == 960 && square.h == 600 && square.y == 60);
}

TEST(whole_multiples_make_every_pixel_alike) {
  StageShape s;
  s.pixel = 1.2;
  s.whole = true;
  const StageRect r = fit_stage(s, 1920, 1080);  // 4 across and 5 down
  CHECK(r.w == 1280 && r.h == 1000 && r.x == 320 && r.y == 40);
  std::map<uint32_t, int> across, down;
  uint32_t sx = 0, sy = 0;
  for (uint32_t x = 0; x < 1920; ++x) {
    if (stage_pixel(s, r, x, 500, &sx, &sy)) ++across[sx];
  }
  for (uint32_t y = 0; y < 1080; ++y) {
    if (stage_pixel(s, r, 900, y, &sx, &sy)) ++down[sy];
  }
  CHECK(across.size() == 320 && down.size() == 200);
  for (const auto& [at, n] : across) CHECK(n == 4);
  for (const auto& [at, n] : down) CHECK(n == 5);
  // No room for one whole pixel each: as large as it can be.
  const StageRect small = fit_stage(s, 160, 120);
  CHECK(small.w == 160 && small.h == 120);
}

TEST(the_border_has_no_pixel_and_doubled_columns_show_the_even_ones) {
  StageShape s;
  s.doubled = true;
  const StageRect r = fit_stage(s, 640, 480);
  uint32_t sx = 0, sy = 0;
  CHECK(!stage_pixel(s, r, 0, 39, &sx, &sy) && !stage_pixel(s, r, 0, 440, &sx, &sy));
  CHECK(stage_pixel(s, r, 0, 40, &sx, &sy) && sx == 0 && sy == 0);
  CHECK(stage_pixel(s, r, 7, 439, &sx, &sy) && sx == 2 && sy == 199);
  CHECK(stage_pixel(s, r, 639, 439, &sx, &sy) && sx == 318);
}
