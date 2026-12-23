// Tests: thrown fire (genres/shooter/flame_stream.hpp, flame_reach.hpp). Two sets of numbers
// measured off a shooter's flamethrower are flown and held to where its flames were at each age, in
// the open, at a square wall and at a leaning one; the same fire at 5, 20 and 200 steps a second is
// the same fire; a pause is never filled; a thin wall lets nothing through; and whom it reaches,
// how often, and when he catches fire.
//
// ge:summary Tests: thrown fire flies, swells and piles up as measured, whatever the step
// ge:keywords test flame-stream flamethrower feed_flames step_flames flames_on warm_body
// ge:skill shooter testing
// ge:test tests/shooter_flame_stream_test.cpp
#include <cmath>
#include <iterator>
#include <string>

#include "check.hpp"
#include "shooter/flame_reach.hpp"
#include "shooter/flame_stream.hpp"

namespace {

namespace sh = ge::shooter;

// The numbers of the gun the tables below were measured on: a long jet the fire behind pushes.
sh::FlameLaw long_jet() {
  sh::FlameLaw law;
  law.life = 1.3684f;
  law.gap = 4;
  law.most = 30;
  law.launch = law.drag = 950;
  law.launch_weak = law.widest_weak = 0.3f;
  law.push = 0.5f;
  law.push_cone = 0.01f;
  law.widest = 140;
  law.throat = 230;
  law.swell = 0.6f;
  law.wall_most = 20;
  return law;
}

// A second set: faster away and sooner spent, with nothing behind it, thrown back by walls.
sh::FlameLaw short_jet() {
  sh::FlameLaw law;
  law.life = 2.125f;
  law.gap = 4;
  law.most = 50;
  law.launch = 1200;
  law.launch_weak = 0.5f;
  law.drag = 2400;
  law.drag_after = 0.02f;
  law.widest = 140;
  law.widest_weak = 0;
  law.throat = 130;
  law.swell = 0.3f;
  law.turn = 2;
  return law;
}

sh::FlameHit open_air(int32_t, sh::Vec3f, sh::Vec3f, float) { return {}; }

// A wall through `at` facing `normal`, solid behind it, as a sweep of a box meets it.
struct Wall {
  sh::Vec3f at, normal;
  bool sky = false;
  sh::FlameHit operator()(int32_t, sh::Vec3f from, sh::Vec3f to, float box) const {
    constexpr float kShort = 0.125f;  // a sweep stops this far off
    const float reach = box * (std::fabs(normal.x) + std::fabs(normal.y) + std::fabs(normal.z));
    const float a = sh::dot(from - at, normal) - reach;
    const float b = sh::dot(to - at, normal) - reach;
    if (a < 0) return {.share = 0, .normal = normal, .solid = true};
    if (b >= 0 || b >= a) return {};
    return {.share = std::max((a - kShort) / (a - b), 0.0f), .normal = normal, .sky = sky};
  }
};
const Wall kSquare{{200, 0, 0}, {-1, 0, 0}};
const Wall kLeaning{{200, 0, 0}, {-0.70710678f, 0, 0.70710678f}};

sh::FlameNozzle ahead(const sh::FlameLaw& law) {
  return {.holder = 1, .law = law, .at = {0, 0, 0}, .way = {1, 0, 0}, .look = {1, 0, 0}};
}

// The stream after `t` seconds in steps of `step`, the nozzle held for the first `held` of them.
template <class Sweep>
sh::FlameStream burnt(const sh::FlameLaw& law, double t, double step, double held, Sweep sweep) {
  sh::FlameStream s;
  const int steps = static_cast<int>(std::lround(t / step));
  for (int i = 0; i <= steps; ++i) {
    if (i * step < held - 1e-9) sh::feed_flames(s, ahead(law), i * step);
    sh::step_flames(s, i * step, sweep);
  }
  return s;
}

struct Seen {
  double age;
  float x, z;
};
template <class Sweep, size_t N>
void holds_to(const char* what, const sh::FlameLaw& law, Sweep sweep, const Seen (&table)[N],
              float within) {
  for (const Seen& row : table) {
    const sh::FlameStream s = burnt(law, row.age, 0.01, 1.0, sweep);
    CHECK(!s.jets.empty() && !s.jets[0].flames.empty());
    const sh::Vec3f at = s.jets[0].flames[0].at;
    const float off = std::hypot(at.x - row.x, at.z - row.z);
    CHECK_MSG(off <= within, std::string(what) + " at " + std::to_string(row.age) +
                                 " s: " + std::to_string(off) + " u from where it was measured (" +
                                 std::to_string(at.x) + ", " + std::to_string(at.z) + ")");
  }
}

TEST(both_sets_fly_as_measured_in_the_open) {
  const Seen far[] = {{0.05, 47.5f, 0},  {0.1, 93.005f, 0},  {0.2, 180.595f, 0},
                      {0.4, 342.38f, 0}, {0.8, 608.095f, 0}, {1.36, 815.48f, 0}};
  holds_to("the long jet", long_jet(), open_air, far, 5.0f);
  const Seen near[] = {
      {0.05, 60, 0}, {0.1, 112.8f, 0}, {0.2, 201.12f, 0}, {0.4, 307.2f, 0}, {0.8, 341.88f, 0}};
  holds_to("the short jet", short_jet(), open_air, near, 1.3f);
}

TEST(both_sets_turn_and_creep_at_a_wall_as_measured) {
  const Seen square[] = {{0.4, 187.015f, 0}, {0.8, 163.0149f, 0}, {1.36, 129.4149f, 0}};
  holds_to("the long jet at a square wall", long_jet(), kSquare, square, 3.0f);
  const Seen leaning[] = {
      {0.4, 196.0617f, 7.8714f}, {0.8, 207.44f, 29.0027f}, {1.36, 223.3698f, 58.5865f}};
  holds_to("the long jet at a leaning wall", long_jet(), kLeaning, leaning, 3.0f);
  const Seen thrown[] = {{0.4, 182.1229f, 0}, {0.8, 158.1226f, 0}};
  holds_to("the short jet at a square wall", short_jet(), kSquare, thrown, 3.0f);
}

TEST(both_sets_swell_as_measured) {
  const auto width = [](const sh::FlameLaw& law, double age) {
    sh::Flame f = sh::light_flame(law, {}, {1, 0, 0}, {1, 0, 0}, 1, 0);
    f.now = age;
    return sh::flame_width(law, f);
  };
  const double ages[] = {0.05, 0.1, 0.2, 0.4, 0.8};
  const float far[] = {6.1154f, 11.2308f, 21.4615f, 52.6995f, 120.9047f};
  const float near[] = {4.2941f, 7.5882f, 28.3192f, 72.2408f, 140};
  for (size_t i = 0; i < std::size(ages); ++i) {
    CHECK(std::fabs(width(long_jet(), ages[i]) - far[i]) < 0.1f);
    CHECK(std::fabs(width(short_jet(), ages[i]) - near[i]) < 0.1f);
  }
}

TEST(a_weak_nozzle_throws_slower_smaller_fire_that_burns_longer) {
  const sh::FlameLaw law = long_jet();
  const sh::Flame gun = sh::light_flame(law, {}, {1, 0, 0}, {1, 0, 0}, 1, 0);
  sh::Flame trap = sh::light_flame(law, {}, {1, 0, 0}, {1, 0, 0}, 0.6f, 0);
  CHECK(gun.speed == 950 && std::fabs(trap.speed - 684) < 0.01f);
  CHECK(std::fabs(sh::flame_life(law, 0.6f) - 1.7105f) < 0.001f);
  trap.now = 1.7;
  CHECK(std::fabs(sh::flame_width(law, trap) - 100.8f) < 0.01f);
}

TEST(the_fire_is_the_same_whatever_the_step) {
  for (const Wall* wall : {&kSquare, &kLeaning}) {
    const sh::FlameStream fine = burnt(long_jet(), 1.0, 0.005, 9, *wall);
    const sh::FlameStream coarse = burnt(long_jet(), 1.0, 0.05, 9, *wall);
    const auto& a = fine.jets[0].flames;
    const auto& b = coarse.jets[0].flames;
    CHECK(a.size() == b.size() && a.size() > 200);
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
      CHECK(std::fabs(a[i].lit - b[i].lit) < 1e-6);
      const float apart = sh::length(a[i].at - b[i].at);
      CHECK_MSG(apart < 6, "flame " + std::to_string(i) + " is " + std::to_string(apart) +
                               " u apart between 200 and 20 steps a second");
    }
  }
}

TEST(a_long_step_spreads_the_most_it_may_light) {
  sh::FlameStream s;
  sh::feed_flames(s, ahead(long_jet()), 0);
  sh::step_flames(s, 0, open_air);
  sh::feed_flames(s, ahead(long_jet()), 0.6);  // room for 142
  sh::step_flames(s, 0.6, open_air);
  const auto& f = s.jets[0].flames;
  CHECK(f.size() == 31);
  // Evenly over the whole step: no hole at either end wider than two flames' spacing.
  CHECK(f[1].lit < 0.0201 && f.back().lit > 0.58);
  for (size_t i = 2; i < f.size(); ++i)
    CHECK(std::fabs(f[i].lit - f[i - 1].lit - (f[2].lit - f[1].lit)) < 1e-9);
}

TEST(a_moving_nozzle_leaves_its_fire_along_its_way) {
  sh::FlameStream s;
  sh::FlameNozzle n = ahead(long_jet());
  sh::feed_flames(s, n, 0);
  sh::step_flames(s, 0, open_air);
  n.at = {0, 50, 0};
  n.way = n.look = {0, 1, 0};
  sh::feed_flames(s, n, 0.05);
  const auto& f = s.jets[0].flames;
  CHECK(f.size() == 12);
  for (size_t i = 1; i < f.size(); ++i) {
    CHECK(std::fabs(f[i].at.y - static_cast<float>(f[i].lit) * 1000) < 0.01f);
    CHECK(f[i].at.y > f[i - 1].at.y && f[i].way.y > f[i - 1].way.y);
    CHECK(std::fabs(sh::length(f[i].way) - 1) < 1e-5f);
  }
}

TEST(letting_go_leaves_the_fire_in_the_air_and_a_pause_is_never_filled) {
  sh::FlameStream s;
  for (int i = 0; i <= 60; ++i) {
    const double t = i * 0.01;
    if (i <= 20 || i >= 50) sh::feed_flames(s, ahead(long_jet()), t);
    sh::step_flames(s, t, open_air);
  }
  CHECK(s.jets.size() == 2 && s.jets[0].holder == 1 && s.jets[1].holder == 1);
  CHECK(!s.jets[0].flames.empty());
  for (const sh::Flame& f : s.jets[0].flames) CHECK(f.lit <= 0.2 + 1e-9);
  for (const sh::Flame& f : s.jets[1].flames) CHECK(f.lit >= 0.5 - 1e-9);
  for (int i = 61; i < 300; ++i) sh::step_flames(s, i * 0.01, open_air);
  CHECK(s.jets.empty());
}

TEST(the_push_goes_when_the_holder_looks_away) {
  const auto furthest = [](sh::Vec3f later) {
    sh::FlameStream s;
    for (int i = 0; i <= 60; ++i) {
      sh::FlameNozzle n = ahead(long_jet());
      if (i > 0) n.look = later;
      sh::feed_flames(s, n, i * 0.01);
      sh::step_flames(s, i * 0.01, open_air);
    }
    return s.jets[0].flames[0].at.x;
  };
  const float held = furthest({1, 0, 0});
  CHECK(held > furthest({0, 1, 0}) + 80);
  CHECK(held > furthest({0.99f, 0.141f, 0}) + 60);
}

TEST(a_thin_wall_the_sky_and_solid_let_nothing_through) {
  for (const double step : {0.005, 0.05, 0.2}) {
    const sh::FlameStream s = burnt(long_jet(), 1.0, step, 9, kSquare);
    for (const sh::Flame& f : s.jets[0].flames) CHECK(f.at.x <= 196);
  }
  Wall sky = kSquare;
  sky.sky = true;
  const sh::FlameStream up = burnt(long_jet(), 1.0, 0.01, 9, sky);
  for (const sh::Flame& f : up.jets[0].flames) CHECK(sh::flame_age(f) < 0.25f);
  const sh::FlameStream buried = burnt(long_jet(), 0.3, 0.01, 9, Wall{{-50, 0, 0}, {-1, 0, 0}});
  CHECK(buried.jets.size() == 1 && buried.jets[0].flames.empty());
}

TEST(a_corner_holds_the_fire_and_a_clock_set_back_clears_it) {
  const auto corner = [](int32_t who, sh::Vec3f from, sh::Vec3f to, float box) {
    const sh::FlameHit a = kSquare(who, from, to, box);
    const sh::FlameHit b = Wall{{0, 0, 20}, {0, 0, -1}}(who, from, to, box);
    return a.share < b.share ? a : b;
  };
  sh::FlameStream s = burnt(long_jet(), 1.3, 0.01, 9, corner);
  for (const sh::Flame& f : s.jets[0].flames) CHECK(f.at.x <= 196 && f.at.z <= 16);
  sh::step_flames(s, 0.2, open_air);
  CHECK(s.jets.empty());
}

TEST(a_law_made_from_a_reach_gets_there) {
  for (const float reach : {300.0f, 450.0f, 900.0f}) {
    const sh::FlameLaw law = sh::flame_law(reach, 0.9f, reach * 0.2f);
    sh::Flame f = sh::light_flame(law, {}, {1, 0, 0}, {1, 0, 0}, 1, 0);
    sh::fly_flame(law, f, 0.9, 0, [](sh::Vec3f, sh::Vec3f, float) { return sh::FlameHit{}; });
    CHECK(std::fabs(f.at.x - reach) < 0.5f);
    CHECK(std::fabs(sh::flame_width(law, f) - reach * 0.2f) < 0.5f);
    CHECK(!sh::flame_over(law, f));
  }
}

TEST(fire_touches_whom_it_holds_ten_times_a_second_whatever_the_step) {
  const sh::FlameTouch rule;
  const auto clear = [](sh::Vec3f, sh::Vec3f, int32_t) { return true; };
  for (const double step : {0.01, 0.013, 0.05}) {
    sh::FlameStream s;
    double next = 0;
    int touches = 0;
    double first = -1;
    for (int i = 0; i * step < 1; ++i) {
      const double t = i * step;
      sh::feed_flames(s, ahead(long_jet()), t);
      sh::step_flames(s, t, open_air);
      if (!sh::touch_due(next, t) || sh::flames_on(s, rule, 2, {200, 0, 0}, clear) == nullptr)
        continue;
      next = sh::touched_until(next, t, rule.every);
      if (first < 0) first = t;
      ++touches;
    }
    CHECK(first > 0.15 && first < 0.3);
    CHECK_MSG(touches >= 7 && touches <= 9, std::to_string(touches) + " touches in a second");
  }
}

TEST(the_holder_is_spared_and_a_blocked_body_is_not_touched) {
  const sh::FlameTouch rule;
  const sh::FlameStream s = burnt(long_jet(), 0.5, 0.01, 9, open_air);
  const auto clear = [](sh::Vec3f, sh::Vec3f, int32_t) { return true; };
  const auto walled = [](sh::Vec3f, sh::Vec3f, int32_t) { return false; };
  const sh::Vec3f beside{100, 20, 0};
  const sh::FlameJet* by = sh::flames_on(s, rule, 2, beside, clear);
  CHECK(by != nullptr && by->holder == 1);
  CHECK(sh::flames_on(s, rule, 1, beside, clear) == nullptr);
  CHECK(sh::flames_on(s, rule, 1, {100, 1, 0}, clear) != nullptr);
  CHECK(sh::flames_on(s, rule, 2, beside, walled) == nullptr);
  CHECK(sh::flames_on(s, rule, 2, {-60, 0, 0}, clear) == nullptr);
}

TEST(a_body_heats_catches_fire_and_cools) {
  const sh::HeatRule rule;
  sh::BodyHeat b;
  int lit_at = 0;
  for (int i = 1; i <= 12 && lit_at == 0; ++i)
    if (sh::warm_body(rule, b, i * 0.1)) lit_at = i;
  CHECK(lit_at == 11 || lit_at == 12);
  CHECK(sh::heat_left(rule, b, 100) == 0);
  CHECK(!sh::warm_body(rule, b, 100) && b.heat == rule.warms);
}

}  // namespace
