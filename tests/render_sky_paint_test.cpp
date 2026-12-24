// engine/render/sky_paint.hpp: every painted type is on, named once and hangs without the air's
// horizon; its rows fill the shader's block and stay the same however long the clock has run; its
// light is what its colours say.
//
// ge:summary Tests for the painted skies: the catalogue, the rows, a long clock, the light
// ge:keywords test render sky painted-sky sky-paint paint_rows paint_light paint_rgb drift
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "render/sky_paint.hpp"
#include "render/sky_style.hpp"

namespace r = ge::render;

namespace {

const r::SkyPaint& paint_of(std::string_view name) {
  for (const r::SkyType& t : r::painted_sky_types())
    if (t.name == name) return t.style.paint;
  CHECK_MSG(false, std::string(name));
  return r::painted_sky_types()[0].style.paint;
}

double sum(const r::PaintColour& c) { return c.r + c.g + c.b; }

}  // namespace

TEST(every_painted_type_is_on_and_a_game_finds_it_by_name) {
  CHECK(r::painted_sky_types().size() > 20);
  for (const r::SkyType& t : r::painted_sky_types()) {
    CHECK_MSG(t.style.paint.on > 0, std::string(t.name));
    r::SkyStyle s;
    CHECK_MSG(r::sky_style_named(t.name, s) && s.paint.on > 0, std::string(t.name));
    CHECK_MSG(t.moons == "none", std::string(t.name));  // the air's moons stay out of it
  }
}

TEST(a_paints_rows_are_finite_and_fill_the_block) {
  for (const r::SkyType& t : r::painted_sky_types()) {
    float rows[r::kPaintRows][4];
    for (auto& row : rows) std::fill(row, row + 4, std::nanf(""));
    r::paint_rows(t.style.paint, 100, true, rows);
    for (int i = 0; i < r::kPaintRows; ++i)
      for (int k = 0; k < 4; ++k)
        CHECK_MSG(std::isfinite(rows[i][k]), std::string(t.name) + " row " + std::to_string(i));
  }
}

TEST(the_drift_stays_smooth_after_a_day) {
  // A tenth of a second moves every row as far after a day as at the start: no jump, no stutter.
  const r::SkyPaint& p = paint_of("maroon");
  float a[r::kPaintRows][4], b[r::kPaintRows][4], c[r::kPaintRows][4], d[r::kPaintRows][4];
  r::paint_rows(p, 1.0, true, a);
  r::paint_rows(p, 1.1, true, b);
  r::paint_rows(p, 86401.0, true, c);
  r::paint_rows(p, 86401.1, true, d);
  bool moved = false;
  for (int i = 0; i < r::kPaintRows; ++i)
    for (int k = 0; k < 4; ++k) {
      const double early = b[i][k] - a[i][k], late = d[i][k] - c[i][k];
      moved |= early != 0;
      const double off = std::fabs(early - late);
      CHECK_MSG(std::min(off, std::fabs(off - 16)) < 1e-4, "row " + std::to_string(i));
    }
  CHECK(moved);
}

TEST(a_paints_light_is_its_mood) {
  CHECK(sum(r::paint_light(paint_of("black"))) == 0);
  const r::PaintColour fire = r::paint_light(paint_of("blaze"));
  CHECK(fire.r > 4 * fire.g && fire.g > fire.b);
  const r::PaintColour cloud = r::paint_light(paint_of("lavender"));
  CHECK(cloud.b > cloud.r && cloud.b < 1);
  CHECK(sum(r::paint_light(paint_of("gold"))) > 3 * sum(r::paint_light(paint_of("murk"))));
  CHECK(sum(r::paint_light(paint_of("pitch"))) > 0);
}

TEST(the_earthly_skies_run_from_night_to_day) {
  const r::PaintColour night = r::paint_light(paint_of("moonlit-cloud"));
  CHECK(night.b > 1.5 * night.r);
  const r::PaintColour dusk = r::paint_light(paint_of("burning-dusk"));
  CHECK(dusk.r > 2 * dusk.g && dusk.g > dusk.b);
  const double last = sum(r::paint_light(paint_of("last-light")));
  const double silver = sum(r::paint_light(paint_of("silver-night")));
  const double lid = sum(r::paint_light(paint_of("overcast")));
  const double summer = sum(r::paint_light(paint_of("summer-day")));
  CHECK(sum(night) < silver && last < silver && silver < lid && lid < summer);
  // The small moon is full: its light comes from behind the eye.
  const r::SkyPaint& p = paint_of("moonlit-cloud");
  CHECK(p.light_elevation == -p.balls[0].elevation);
}

TEST(a_display_colour_is_made_linear) {
  const r::PaintColour c = r::paint_rgb(255, 0, 188);
  CHECK(c.r == 1 && c.g == 0);
  CHECK(std::fabs(c.b - 0.5029) < 1e-3);
}
