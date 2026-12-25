// engine/water/standing: a sheet of water held upright. A blow's ring runs out, comes back off the
// frame and dies down; the water swells toward a body before it, on that body's side and only
// close by, closes round it and lets go; a splash throws drops out of the face it leaves by and
// every one of them comes back to the sheet; the same calls give the same water.
//
// ge:summary Tests for standing water: rings, the reach for a body, crowns and drops, sameness
// ge:keywords test water standing teleporter reach arms splash crown drops ring deterministic
// ge:skill water testing
#include "water/standing.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"

namespace {

namespace gw = ge::water;

gw::StandingSettings still() {
  gw::StandingSettings s;
  s.breath = 0;
  return s;
}

struct Range {
  double low = 0, high = 0, close = 0;
};
Range range_of(const gw::StandingWater& w) {
  std::vector<float> f;
  gw::standing_field(w, f);
  Range r;
  for (size_t i = 0; i < f.size(); i += 4) {
    r.low = std::min(r.low, static_cast<double>(f[i]));
    r.high = std::max(r.high, static_cast<double>(f[i]));
    r.close = std::max(r.close, static_cast<double>(f[i + 3]));
  }
  return r;
}

double height_at(const gw::StandingWater& w, double x, double y) {
  std::vector<float> f;
  gw::standing_field(w, f);
  const int i = std::clamp(static_cast<int>((x + w.half[0]) / w.cell[0]), 0, w.nx - 1);
  const int j = std::clamp(static_cast<int>((y + w.half[1]) / w.cell[1]), 0, w.ny - 1);
  return static_cast<double>(
      f[(static_cast<size_t>(j) * static_cast<size_t>(w.nx) + static_cast<size_t>(i)) * 4]);
}

gw::StandingBody someone(double away) {
  gw::StandingBody b;
  b.id = 7;
  b.at[1] = -0.3;
  b.at[2] = away;
  return b;
}

void wait(gw::StandingWater& w, double s, std::vector<gw::StandingBody> about = {}) {
  for (int i = 0; i < static_cast<int>(std::lround(s * 60)); ++i)
    gw::step_standing(w, 1.0 / 60, about);
}

}  // namespace

TEST(a_ring_reaches_the_frame_and_dies_down) {
  gw::StandingWater w = gw::make_standing(0.6, 1.2, still(), 1);
  gw::stir_standing(w, 0, 0, 2, 0.05);
  CHECK(std::fabs(height_at(w, 0.5, 0)) < 1e-9);
  double most = 0;
  for (int i = 0; i < 40; ++i) {
    wait(w, 1.0 / 60);
    most = std::max(most, std::fabs(height_at(w, 0.5, 0)));
  }
  CHECK(most > 1e-3);
  wait(w, 6);
  const Range r = range_of(w);
  CHECK(r.high - r.low < 1e-3);
}

TEST(the_water_reaches_for_whoever_is_close) {
  for (const double side : {1.0, -1.0}) {
    gw::StandingWater far = gw::make_standing(0.6, 1.2, still(), 1), near = far;
    wait(far, 1.5, {someone(2 * side)});
    wait(near, 1.5, {someone(0.6 * side)});
    const Range a = range_of(far), b = range_of(near);
    CHECK(std::max(a.high, -a.low) < 0.05);
    CHECK((side > 0 ? b.high : -b.low) > 0.35);  // out on the body's own side
    CHECK((side > 0 ? -b.low : b.high) < 0.12);
    CHECK(b.close > 0.5);
    double at[2];
    CHECK(gw::standing_holds(near, at));
    wait(near, 6);  // gone: it lets go and lies still again
    const Range c = range_of(near);
    CHECK(c.high - c.low < 3e-3);
    CHECK(!gw::standing_holds(near, at));
  }
}

TEST(a_body_beside_the_frame_is_left_alone) {
  gw::StandingWater w = gw::make_standing(0.6, 1.2, still(), 1);
  gw::StandingBody b = someone(0.5);
  b.at[0] = 1.4;
  wait(w, 1.5, {b});
  const Range r = range_of(w);
  CHECK(r.high - r.low < 0.02);
}

TEST(a_splash_flies_out_of_one_face_and_comes_back) {
  gw::StandingWater w = gw::make_standing(0.6, 1.2, still(), 3);
  gw::StandingSplash s;
  s.way[2] = -1;
  s.drops = 60;
  s.wide = 0.2;
  gw::splash_standing(w, s);
  CHECK(w.drops.size() == 60);
  double farthest = 0;
  for (int i = 0; i < 40; ++i) {
    wait(w, 1.0 / 60);
    for (const gw::StandingDrop& d : w.drops) {
      double at[3], v[3];
      if (!gw::drop_at(d, w.time, at, v)) continue;
      CHECK(at[2] < 1e-4);  // never through to the other side
      farthest = std::min(farthest, at[2]);
    }
  }
  CHECK(farthest < -0.3);
  for (const gw::StandingDrop& d : w.drops) {
    CHECK(std::fabs(d.to[0]) <= 0.6f);
    CHECK(std::fabs(d.to[1]) <= 1.2f);
  }
  wait(w, 2);
  CHECK(w.drops.empty());
  CHECK(w.crowns.empty());
}

// However much goes through it and however long a frame takes, it stays a sheet.
TEST(a_storm_of_shots_stays_bounded) {
  gw::StandingWater w = gw::make_standing(0.6, 1.2, gw::StandingSettings{}, 9);
  for (int i = 0; i < 300; ++i) {
    gw::StandingSplash s;
    s.at[0] = 0.5 * std::sin(i * 1.7);
    s.at[1] = std::cos(i * 0.9);
    s.push = i % 2 == 0 ? 4 : -4;
    gw::splash_standing(w, s);
    gw::step_standing(w, i % 7 == 0 ? 5.0 : 0.02, {});
    CHECK(w.drops.size() <= gw::kMaxStandingDrops);
  }
  const Range r = range_of(w);
  CHECK(r.high < 1.5);
  CHECK(r.low > -1.5);
}

TEST(the_same_calls_give_the_same_water) {
  std::vector<float> f[2];
  for (std::vector<float>& out : f) {
    gw::StandingWater w = gw::make_standing(0.6, 1.2, gw::StandingSettings{}, 11);
    gw::splash_standing(w, {});
    wait(w, 1, {someone(0.7)});
    gw::standing_field(w, out);
  }
  CHECK(f[0] == f[1]);
}

// A drawer's slopes are those of the heights beside it, over the arms and the crowns as well.
TEST(the_slopes_are_the_surfaces_own) {
  for (const bool round : {false, true}) {
    gw::StandingWater w = gw::make_standing(1.1, 1.2, gw::StandingSettings{}, 5);
    w.round = round;
    wait(w, 0.8, {someone(0.6)});
    gw::StandingSplash s;
    s.wide = 0.3;
    gw::splash_standing(w, s);
    wait(w, 0.1, {someone(0.6)});
    std::vector<float> f;
    gw::standing_field(w, f);
    const auto nx = static_cast<size_t>(w.nx), ny = static_cast<size_t>(w.ny);
    CHECK(f.size() == nx * ny * 4);
    const auto height = [&](size_t i, size_t j) {
      return static_cast<double>(f[(j * nx + i) * 4]);
    };
    double worst = 0, steepest = 0;
    for (size_t j = 1; j + 1 < ny; ++j)
      for (size_t i = round ? 0 : 1; i + (round ? 0 : 1) < nx; ++i) {
        const double across =
            (height((i + 1) % nx, j) - height((i + nx - 1) % nx, j)) / (2 * w.cell[0]);
        const double up = (height(i, j + 1) - height(i, j - 1)) / (2 * w.cell[1]);
        worst = std::max({worst, std::fabs(across - static_cast<double>(f[(j * nx + i) * 4 + 1])),
                          std::fabs(up - static_cast<double>(f[(j * nx + i) * 4 + 2]))});
        steepest = std::max(steepest, std::fabs(across));
      }
    CHECK(worst < 1e-4);
    CHECK(steepest > 1);
  }
}

TEST(a_ring_runs_on_round_a_column) {
  // Set off at one edge it is as tall as far beyond the other: the edges are one.
  gw::StandingWater w = gw::make_standing(1.8, 1.2, still(), 1);
  w.round = true;
  gw::stir_standing(w, 1.79, 0, 2, 0.08);
  wait(w, 0.15);
  const double cell = w.cell[0];
  double most = 0;
  for (int i = 1; i < 12; ++i) {
    const double here = height_at(w, 1.8 - (i - 0.5) * cell, 0);
    const double there = height_at(w, -1.8 + (i - 0.5) * cell, 0);
    most = std::max(most, std::fabs(here));
    CHECK(std::fabs(here - there) < 0.25 * std::fabs(here) + 2e-3);
  }
  CHECK(most > 5e-3);
  // Somebody beside the seam draws it out on both sides of it.
  gw::StandingWater v = gw::make_standing(1.8, 1.2, still(), 1);
  v.round = true;
  gw::StandingBody b = someone(0.6);
  b.at[0] = 1.79;
  wait(v, 1.5, {b});
  double out[2] = {0, 0};
  for (int j = 0; j < 24; ++j)
    for (int i = 1; i < 12; ++i) {
      out[0] = std::max(out[0], height_at(v, 1.8 - i * cell, 0.1 * j - 1.15));
      out[1] = std::max(out[1], height_at(v, -1.8 + i * cell, 0.1 * j - 1.15));
    }
  CHECK(out[0] > 0.2 && out[1] > 0.2);
}

TEST(drops_sag_down_a_wall_and_nowhere_on_a_floor) {
  double low[2] = {0, 0};
  for (int flat = 0; flat < 2; ++flat) {
    gw::StandingWater w = gw::make_standing(0.8, 1.2, {}, 7);
    if (flat != 0) w.down[1] = 0;
    gw::StandingSplash s;
    s.drops = 300;
    gw::splash_standing(w, s);
    for (const gw::StandingDrop& d : w.drops) low[flat] += static_cast<double>(d.lands[1]) / 300;
  }
  CHECK(low[0] < low[1] - 0.3);
  CHECK(std::fabs(low[1]) < 0.1);
}
