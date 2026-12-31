// A camera never shakes (engine/movie/moment.cpp § STEADY): posts, corners, corridors, flicks,
// respawns and teleporters, slowed and not, at 24, 60 and 120 pictures a second.
//
// ge:summary Tests: a following or aimed camera moves smoothly past walls, flicks and respawns
// ge:keywords test movie camera shake jitter smooth wall post respawn teleporter follow orbit
// ge:skill movie testing
// ge:test tests/movie_steady_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include "check.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"

namespace mv = ge::movie;
using mv::Vec3;

namespace {

using Way = std::function<void(double t, mv::Taken& k)>;
using Clear = std::function<double(const Vec3&, const Vec3&)>;

struct Worst {
  double step = 0, turn = 0;  // the change of each from picture to picture, at 60 a second
  double step_at = 0, turn_at = 0;
  Vec3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};  // where the eye was
  int cuts = 0;                                     // leaps of the eye that are no change of shot
};

// One player's way as a recording of 77 frames a second, filmed by `camera`.
Worst film(const Way& way, const Clear& clear, const std::string& cameras, double speed, int fps,
           const std::string& moves = "") {
  mv::Stage stage;
  if (clear)
    stage.clear = [clear](const Vec3& a, const Vec3& b, const mv::Footage* f) {
      return f ? clear(a, b) : 0;  // the walls asked about are the recording's
    };
  stage.footage = [&](const std::string& file, mv::Footage& f, std::string&) {
    f.file = file, f.map = "hall", f.seconds = 12;
    mv::FootagePlayer p{"Ada", 22, {}};
    for (double t = 0; t <= 12; t += 1.0 / 77) {
      mv::Taken k;
      way(t, k);
      k.at_s = t;
      p.frames.push_back(k);
    }
    f.players.push_back(std::move(p));
    return true;
  };
  char head[200];
  std::snprintf(head, sizeof head, "scene \"s\" from d 2 to 10 at speed %g\n", speed);
  const std::string text =
      "demo d a.ged\nplayer ada \"Ada\"\n" + cameras + head + "  cut to c\n" + moves;
  mv::Script script;
  std::vector<mv::Problem> problems;
  mv::Plan plan;
  Worst w;
  if (!mv::read_script(text, script, problems) || !mv::make_plan(script, stage, plan, problems)) {
    std::printf("%s\n", mv::problem_text(problems).c_str());
    w.step = 1e9;
    return w;
  }
  const double k = fps / 60.0;
  std::array<ge::camera::Pose, 3> p;
  int run = 0;
  for (int i = 0; i / double(fps) < plan.seconds; i++) {
    const mv::Moment m = mv::moment_at(plan, i / double(fps));
    p = {p[1], p[2], m.pose};
    const auto by = [&](size_t a) {
      return Vec3{p[a + 1].eye.x - p[a].eye.x, p[a + 1].eye.y - p[a].eye.y,
                  p[a + 1].eye.z - p[a].eye.z};
    };
    const auto size = [](const Vec3& v) { return ge::core::hypot3(v.x, v.y, v.z); };
    w.low = {std::min(w.low.x, m.pose.eye.x), 0, std::min(w.low.z, m.pose.eye.z)};
    w.high = {std::max(w.high.x, m.pose.eye.x), 0, std::max(w.high.z, m.pose.eye.z)};
    run++;
    if (run > 1 && size(by(1)) * k > 60) w.cuts++, run = 1;
    if (run < 3) continue;
    const Vec3 a = by(0), b = by(1);
    // A change of a step a picture is by the square of the time between them.
    const double step = size({b.x - a.x, b.y - a.y, b.z - a.z}) * k * k;
    const double turn = std::fabs(ge::core::angle_diff(p[0].yaw, p[1].yaw) -
                                  ge::core::angle_diff(p[1].yaw, p[2].yaw)) *
                        57.3 * k * k;
    if (step > w.step) w.step = step, w.step_at = m.t;
    if (turn > w.turn) w.turn = turn, w.turn_at = m.t;
  }
  return w;
}

constexpr const char* kBehind = "camera c behind ada 110 up 30\n";

void smooth(const char* what, const Way& way, const Clear& clear, const std::string& cameras,
            int cuts = 0, const std::string& moves = "") {
  for (const double speed : {1.0, 0.25})
    for (const int fps : {24, 60, 120}) {
      if (fps == 120 ? speed != 1 : speed == 0.25 && fps == 24) continue;
      const Worst w = film(way, clear, cameras, speed, fps, moves);
      if (w.step > 1.5 || w.turn > 0.5 || w.cuts != cuts)
        std::printf("%s, speed %g, %d a second: step %.2f at %.2f, turn %.2f at %.2f, %d cuts\n",
                    what, speed, fps, w.step, w.step_at, w.turn, w.turn_at, w.cuts);
      CHECK(w.step <= 1.5);
      CHECK(w.turn <= 0.5);
      CHECK(w.cuts == cuts);
    }
}

void straight(double t, mv::Taken& k) { k.pos = {320 * t, 0, 0}, k.yaw = ge::core::kPi / 2; }

// The open share of a line where it first meets a thing standing over `in`.
double until(const Vec3& a, const Vec3& b, const std::function<bool(const Vec3&)>& in) {
  for (int i = 0; i <= 60; i++) {
    const double s = i / 60.0;
    if (in({a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s, a.z + (b.z - a.z) * s})) return s;
  }
  return 1;
}

}  // namespace

TEST(past_posts_narrower_than_a_look) {
  const Clear posts = [](const Vec3& a, const Vec3& b) {
    return until(a, b, [](const Vec3& p) {
      const double x = p.x - 150 * std::floor(p.x / 150);
      return x < 7 && p.z > 20 && p.z < 60;
    });
  };
  smooth("posts", straight, posts, "camera c behind ada 60 up 20 side -90\n");
  CHECK(film(straight, posts, kBehind, 0.1, 60).turn <= 0.5);
  smooth("posts, right", straight, posts, "camera c behind ada 60 up 20 side 90\n");
}

TEST(into_a_corner_and_out_again) {
  // To the wall, about, and back, with the room no longer than the camera is behind.
  const Way way = [](double t, mv::Taken& k) {
    const double u = t / 3 - std::floor(t / 3);
    const bool out = u < 0.5;
    k.pos = {out ? 960 * u : 960 * (1 - u), 0, 0};
    k.yaw = out ? ge::core::kPi / 2 : -ge::core::kPi / 2;
  };
  const Clear room = [](const Vec3& a, const Vec3& b) {
    return until(a, b,
                 [](const Vec3& p) { return p.x < -20 || p.x > 500 || p.z < -40 || p.z > 40; });
  };
  smooth("corner", way, room, kBehind);
  smooth("corner, orbit", way, room, kBehind, 0, "  c orbits ada 200 over 4\n");
  smooth("corner, rise", way, room, kBehind, 0, "  c rises 80 over 2\n");
  // Round them, it is still in the room.
  const Worst w = film(way, room, kBehind, 1, 60, "  c orbits ada 200 over 4\n");
  CHECK(w.low.x > -24 && w.high.x < 504 && w.low.z > -44 && w.high.z < 44);
}

TEST(a_player_who_looks_about_in_flicks) {
  const Way way = [](double t, mv::Taken& k) {
    straight(t, k);
    k.yaw += ge::core::kPi * std::floor(t * 1.7);
  };
  smooth("flicks", way, nullptr, kBehind);
}

TEST(a_shot_stays_where_a_life_ended) {
  // Dead at 8.5, back at 9.2 far away; the scene is over at 10.
  const Way way = [](double t, mv::Taken& k) {
    straight(std::min(t, 8.5), k);
    k.there = t < 8.5 || t > 9.2;
    if (t > 9.2) k.pos = {-900 + 320 * (t - 9.2), 100, 700};
  };
  smooth("respawn", way, nullptr, kBehind);
  smooth("respawn, planted", way, nullptr, "camera c at 1200 600 200 looks at ada\n");
}

TEST(and_goes_with_them_by_a_cut_in_the_middle_of_one) {
  const Way way = [](double t, mv::Taken& k) {
    straight(t, k);
    if (t > 6) k.pos.z += 3000;
  };
  smooth("teleporter", way, nullptr, kBehind, 1);
}

TEST(whatever_the_player_and_the_walls_do) {
  for (uint32_t seed = 1; seed <= 3; seed++) {
    ge::core::Rng r{seed};
    std::array<Vec3, 80> v;
    std::array<double, 80> yaw;
    for (Vec3& x : v)
      x = {ge::core::next(r) * 800 - 400, ge::core::next(r) * 200, ge::core::next(r) * 800 - 400};
    for (double& y : yaw) y = ge::core::next(r) * 6.28;
    // A new way to run and look every sixth of a second.
    const Way way = [&](double t, mv::Taken& k) {
      Vec3 p{0, 0, 0};
      const double n = t * 6;
      for (int i = 0; i < n; i++) {
        const double w = std::min(1.0, n - i) / 6;
        p = {p.x + v[size_t(i)].x * w, p.y, p.z + v[size_t(i)].z * w};
      }
      k.pos = p, k.yaw = yaw[size_t(n)];
    };
    const Clear any = [&](const Vec3& a, const Vec3& b) {
      return until(a, b, [](const Vec3& p) {
        return std::fmod(std::fabs(p.x), 130) < 11 || std::fmod(std::fabs(p.z), 170) < 9;
      });
    };
    for (const int fps : {24, 60}) {
      const Worst w = film(way, any, kBehind, 1, fps);
      if (w.step > 1.5 || w.turn > 0.5)
        std::printf("seed %u, %d: step %.2f at %.2f, turn %.2f at %.2f\n", seed, fps, w.step,
                    w.step_at, w.turn, w.turn_at);
      CHECK(w.step <= 1.5);
      CHECK(w.turn <= 0.5);
    }
  }
}
