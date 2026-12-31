// engine/wind/passing.hpp: a wake keeps the push the body gave the air however it widens; near and
// fast is felt more than far and slow, a runner far more than a rocket of the same speed at the
// same distance; what is left dies; a jump lays no wake between its two ends.
//
// ge:summary Test: the air a passing body moves: push kept, distance, speed, size, decay, a jump
// ge:keywords test wind wake passing-body runner rocket drag shove teleport
// ge:skill water testing
#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "wind/passing.hpp"

namespace {

namespace gw = ge::wind;

// The most air at `off` m beside the path of a body going by along +x, from `from` s after it.
double most(const gw::Body& body, double speed, double off, double from = -1,
            double* sum_x = nullptr) {
  gw::PassingAir air;
  double out = 0;
  const double dt = 1.0 / 60;
  for (int i = -60; i < 240; i++) {
    const double t = 10 + i * dt;
    const double at[3] = {speed * i * dt, 0, 0}, v[3] = {speed, 0, 0};
    if (at[0] < 12) gw::pass_body(air, 7, body, at, v, t);
    gw::settle(air, t);
    const gw::Air a = gw::passing_at(air, 0, 0, off, t);
    if (i * dt >= from) out = std::max(out, a.speed);
    if (sum_x) *sum_x += a.x * dt;
  }
  return out;
}

}  // namespace

TEST(a_wake_keeps_the_push_it_was_given) {
  for (const gw::Body& b : {gw::kRunner, gw::ball_body(0.06)}) {
    double was = 0;
    for (const double way : {0.0, 1.0, 8.0, 40.0}) {
      const gw::Wake w = gw::wake_behind(b, way);
      const double push = w.share * w.width *
                          (3.141592653589793 * w.width + 2 * 1.7724538509055161 * b.half_height);
      CHECK_MSG(std::fabs(push - 0.5 * b.drag_m2) < 1e-6 * b.drag_m2 + 1e-9, "push kept");
      CHECK(w.width > was);
      was = w.width;
    }
  }
  // A small body's wake falls as the two thirds power of the way.
  const double far = gw::wake_behind(gw::ball_body(0.05), 400).share;
  CHECK(std::fabs(gw::wake_behind(gw::ball_body(0.05), 3200).share / far - 0.25) < 0.01);
}

TEST(near_fast_and_big_moves_more_air) {
  const double near = most(gw::kRunner, 8, 0.5), far = most(gw::kRunner, 8, 1.2);
  const double walk = most(gw::kRunner, 2, 0.5), rocket = most(gw::ball_body(0.06), 20, 0.5);
  const std::string all = std::to_string(near) + " " + std::to_string(far) + " " +
                          std::to_string(walk) + " " + std::to_string(rocket) + " " +
                          std::to_string(most(gw::ball_body(0.06), 20, 0.15));
  CHECK_MSG(near > 1 && near < 4 && far < 0.4 * near && far > 0.1, all);
  CHECK_MSG(walk < 0.35 * near && rocket < 0.15 * near, all);
  CHECK(most(gw::kRunner, 8, 5) == 0);
  // It goes the runner's way, and is over in the wake's life.
  double along = 0;
  CHECK(most(gw::kRunner, 8, 0.5, 3.5, &along) < 0.1 && along > 0);
}

TEST(a_jump_leaves_no_wake_between) {
  gw::PassingAir air;
  const double v[3] = {8, 0, 0};
  for (int i = 0; i < 30; i++) {
    const double at[3] = {8.0 * i / 60 + (i < 15 ? 0 : 30), 0, 0};
    gw::pass_body(air, 1, gw::kRunner, at, v, 1 + i / 60.0);
  }
  gw::settle(air, 1.5);
  CHECK(air.paths.size() == 2);
  CHECK(gw::passing_at(air, 16, 0, 0, 1.5).speed == 0);
  CHECK(gw::passing_at(air, 1, 0, 0, 1.5).speed > 0.5);
  gw::settle(air, 9);
  CHECK(air.paths.empty());
}
