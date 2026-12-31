// engine/render/flame.hpp: a flame's light sits in its gas, flickers as the flame does with the
// flame's seed and is as bright as its luminance over its area; its bounds hold its gas and lean
// with the wind.
//
// ge:summary Tests for flames: the flame's light, its flicker and its bounds
// ge:keywords test render flame flame_light flame_level flame_bounds
// ge:skill render testing
#include <algorithm>
#include <cmath>

#include "check.hpp"
#include "render/flame.hpp"
#include "render/lights.hpp"

namespace {

namespace r = ge::render;

const double kBase[3] = {3, 1, -2};

}  // namespace

TEST(a_flame_lights_as_it_burns) {
  const r::Flame f = r::torch_flame(kBase, 42);
  const r::LocalLight l = r::flame_light(f);
  CHECK(l.flicker == r::Flicker::flame && l.seed == 42 && l.rate_hz == f.rate_hz);
  // In its gas, low down.
  CHECK(std::fabs(l.position[0] - kBase[0]) < 1e-9 && l.position[1] > kBase[1] &&
        l.position[1] < kBase[1] + f.height_m * 0.5);
  // A torch's 40 to 200 cd; a candle's about one.
  CHECK(l.candela > 40 && l.candela < 200);
  const r::LocalLight c = r::flame_light(r::candle_flame(kBase, 1));
  CHECK(c.candela > 0.4f && c.candela < 3);
  CHECK(l.colour[0] > l.colour[1] && l.colour[1] > l.colour[2]);
  CHECK(l.range_m > 5 && l.range_m <= 40);
  for (int i = 0; i < 15; ++i) {
    const double t = i * 0.137;
    CHECK_BITS(r::flame_level(f, t), r::flicker_level(l, t));
  }
}

TEST(the_bounds_hold_the_gas_and_lean_downwind) {
  r::Flame f = r::torch_flame(kBase, 7);
  double lo[3], hi[3];
  r::flame_bounds(f, lo, hi);
  CHECK(lo[1] < kBase[1] && hi[1] >= kBase[1] + f.height_m * 1.3);
  CHECK(lo[0] <= kBase[0] - f.radius_m && hi[0] >= kBase[0] + f.radius_m);
  f.wind[0] = 2;  // a draught along +x
  double lo2[3], hi2[3];
  r::flame_bounds(f, lo2, hi2);
  CHECK(hi2[0] > hi[0] + 0.3 && std::fabs(lo2[0] - lo[0]) < 1e-9);
  // Its light leans with it.
  CHECK(r::flame_light(f).position[0] > kBase[0]);
}

TEST(a_flame_puffs_by_its_width_and_its_level_swings_round_one) {
  // 1.5 / sqrt(width): a 10 cm torch about 4.7 a second, a 1 m fire 1.5, held in 1..12.
  CHECK(std::abs(r::flame_puff_hz(0.1f) - 4.743f) < 1e-3f);
  CHECK(std::abs(r::flame_puff_hz(1.0f) - 1.5f) < 1e-6f);
  CHECK(r::flame_puff_hz(0.0f) == 12.0f && r::flame_puff_hz(100.0f) == 1.0f);
  const double base[3] = {0, 0, 0};
  r::Flame f = r::torch_flame(base, 5);
  CHECK(r::flame_puff_rate(f) == r::flame_puff_hz(2 * f.radius_m));
  f.puff_hz = 2;
  CHECK(r::flame_puff_rate(f) == 2.0f);
  // Over many puffs the level averages one and swings about a seventh either way.
  double sum = 0, lo = 9, hi = 0;
  for (int i = 0; i < 4000; ++i) {
    const double l = r::flame_puff_level(f, i * 0.01);
    sum += l;
    lo = std::min(lo, l);
    hi = std::max(hi, l);
  }
  CHECK(std::abs(sum / 4000 - 1) < 0.01);
  CHECK(lo > 0.86 && lo < 0.89 && hi > 1.11 && hi < 1.14);
  // The phase advances at the rate on average, never backwards.
  for (int i = 0; i < 400; ++i)
    CHECK(r::flame_puff_phase(3, (i + 1) * 0.01, 0.3) > r::flame_puff_phase(3, i * 0.01, 0.3));
}

// Air that starts and stops: the flame leans over in the time its gas takes to climb, swings a
// little past, stands up again, and does the same at 30 and at 240 frames a second.
TEST(a_flame_leans_over_and_stands_up_again) {
  const double base[3] = {0, 0, 0}, wind[3] = {1, 0, 0}, still[3] = {0, 0, 0};
  float mid[2] = {0, 0};
  const int rates[2] = {30, 240};
  for (size_t i = 0; i < 2; ++i) {
    ge::render::Flame f = ge::render::torch_flame(base, 1);
    ge::render::FlameBend bend;
    float most = 0;
    for (int k = 0; k < rates[i]; ++k) {
      ge::render::bend_flame(f, bend, wind, 1.0 / rates[i]);
      if (k == rates[i] / 5) mid[i] = f.wind[0];
      most = std::max(most, f.wind[0]);
    }
    CHECK(most > 1.02f && most < 1.3f);
    CHECK(std::fabs(f.wind[0] - 1) < 0.1f && f.wind[2] == 0.0f);
    for (int k = 0; k < 3 * rates[i]; ++k) ge::render::bend_flame(f, bend, still, 1.0 / rates[i]);
    CHECK(std::fabs(f.wind[0]) < 0.01f);
  }
  CHECK(mid[0] > 0.3f && mid[0] < 1.0f && std::fabs(mid[0] - mid[1]) < 0.15f);
}
