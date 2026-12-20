// A thing on a path (kits/gen3/path.hpp): every kind's place and rate at a time against numbers
// worked by hand: linear, linear for a duration before, during and after it, the sine at a
// quarter turn, gravity and low gravity, floating's steady sink, accelerate from rest to the
// delta's speed and decelerate to rest, both held after the end, the resting kinds; a game's
// numbering, and a number with no rule resting at the base.
//
// ge:summary Tests: every path kind's place and rate at a time, a game's numbers for the kinds
// ge:keywords test gen3 path trajectory path_at path_rate_at accelerate decelerate floating
// ge:skill gen3 testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "gen3/path.hpp"

namespace g3 = ge::gen3;
using ge::shooter::Vec3f;

namespace {

const std::string kLook = "; read kits/gen3/path.hpp (skill: gen3)";

g3::Path path(g3::PathKind kind, Vec3f delta, int32_t duration = 0) {
  g3::Path p;
  p.kind = kind;
  p.time = 1000;
  p.duration = duration;
  p.base = {10, 20, 30};
  p.delta = delta;
  return p;
}

bool near(Vec3f a, Vec3f b, float tol = 1e-3f) {
  return std::fabs(a.x - b.x) <= tol && std::fabs(a.y - b.y) <= tol && std::fabs(a.z - b.z) <= tol;
}

std::string text(Vec3f v) {
  return "(" + std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z) + ")";
}

}  // namespace

TEST(linear_and_linear_for_a_duration) {
  const g3::Path lin = path(g3::PathKind::linear, {100, 0, 0});
  CHECK(near(g3::path_at(lin, 1500), {60, 20, 30}));
  CHECK(near(g3::path_rate_at(lin, 1500), {100, 0, 0}));
  const g3::Path stop = path(g3::PathKind::linear_stop, {100, 0, 0}, 500);
  CHECK_MSG(near(g3::path_at(stop, 500), {10, 20, 30}), "before the start: the base" + kLook);
  CHECK_MSG(near(g3::path_at(stop, 3000), {60, 20, 30}), "after the end: the end" + kLook);
  CHECK(near(g3::path_rate_at(stop, 3000), {0, 0, 0}));
  CHECK(near(g3::path_rate_at(stop, 1200), {100, 0, 0}));
}

TEST(the_sine_swings_its_delta_each_way) {
  const g3::Path s = path(g3::PathKind::sine, {0, 0, 8}, 4000);
  CHECK_MSG(near(g3::path_at(s, 2000), {10, 20, 38}),
            "a quarter turn: the full reach, got " + text(g3::path_at(s, 2000)) + kLook);
  CHECK_MSG(near(g3::path_rate_at(s, 1000), {0, 0, 4}), "the rate's half reach" + kLook);
}

TEST(gravity_low_gravity_and_floating) {
  const g3::Path g = path(g3::PathKind::gravity, {0, 0, 0});
  CHECK(near(g3::path_at(g, 2000), {10, 20, 30 - 400}));
  CHECK(near(g3::path_rate_at(g, 2000), {0, 0, -800}));
  const g3::Path low = path(g3::PathKind::low_gravity, {0, 0, 0});
  CHECK(near(g3::path_at(low, 2000), {10, 20, 30 - 120}));
  const g3::Path f = path(g3::PathKind::floating, {0, 0, 0});
  CHECK_MSG(near(g3::path_at(f, 3000), {10, 20, 30 - 160}),
            "floating sinks 80 a second, got " + text(g3::path_at(f, 3000)) + kLook);
  CHECK(near(g3::path_rate_at(f, 3000), {0, 0, -320}));
  g3::PathRules moon;
  moon.gravity = 100;
  CHECK_MSG(near(g3::path_at(g, 2000, moon), {10, 20, 30 - 50}), "a game's own gravity" + kLook);
}

TEST(accelerate_and_decelerate_over_their_duration) {
  // 2 s to 100 units a second: rate 50, half the rate times t squared.
  const g3::Path a = path(g3::PathKind::accelerate, {100, 0, 0}, 2000);
  CHECK_MSG(near(g3::path_at(a, 2000), {35, 20, 30}),
            "1 s in: 25 out, got " + text(g3::path_at(a, 2000)) + kLook);
  CHECK_MSG(near(g3::path_at(a, 9000), {110, 20, 30}), "held at the end: 100 out" + kLook);
  CHECK(near(g3::path_rate_at(a, 9000), {0, 0, 0}));
  const g3::Path d = path(g3::PathKind::decelerate, {100, 0, 0}, 2000);
  CHECK_MSG(near(g3::path_at(d, 2000), {85, 20, 30}),
            "1 s in: 75 out, got " + text(g3::path_at(d, 2000)) + kLook);
  CHECK(near(g3::path_at(d, 9000), {110, 20, 30}));
  CHECK(near(g3::path_rate_at(d, 2000), {100, 0, 0}));
}

TEST(a_games_numbers_and_a_kind_with_no_rule) {
  g3::PathKinds kinds;
  kinds.by_number[0] = g3::PathKind::still;
  kinds.by_number[1] = g3::PathKind::none;
  kinds.by_number[2] = g3::PathKind::paused;
  kinds.count = 3;
  CHECK(kinds.of(2) == g3::PathKind::paused);
  CHECK(kinds.of(7) == g3::PathKind::none && kinds.of(-1) == g3::PathKind::none);
  CHECK(!g3::path_known(kinds.of(1)));
  g3::Path p = path(g3::PathKind::none, {5, 5, 5});
  CHECK_MSG(near(g3::path_at(p, 5000), {10, 20, 30}), "no rule rests at the base" + kLook);
  p.kind = g3::PathKind::paused;
  CHECK(near(g3::path_rate_at(p, 5000), {0, 0, 0}));
}
