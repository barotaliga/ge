// Steps as events (genres/shooter/footfalls.hpp): feet that come down in a pose, steps a game
// tells, a stride of our own, and what makes none: standing, the air, a jump to another place.
//
// ge:summary Tests which foot lands where and when, landings, and what is no step
// ge:keywords test footfalls step landing stride told standing airborne teleport
// ge:skill shooter testing
#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include "check.hpp"
#include "shooter/footfalls.hpp"

namespace sh = ge::shooter;

namespace {

constexpr double kDt = 1.0 / 72, kRunMs = 8;

struct Walk {
  std::vector<sh::Footfall> falls;
  sh::Footfalls state;
};

// `seconds` of a body `set` places each frame (its time in).
Walk walk(double seconds, const std::function<void(sh::WalkingBody&, double)>& set) {
  Walk w;
  std::vector<sh::Footfall> now;
  for (int step = 0; step * kDt < seconds; ++step) {
    const double t = step * kDt;
    sh::WalkingBody b{.id = 7, .floor = true, .feet = {}};
    set(b, t);
    sh::step_footfalls(w.state, {&b, 1}, 100 + t, now);
    w.falls.insert(w.falls.end(), now.begin(), now.end());
  }
  return w;
}

// Two feet, two strides a second, each up to 0.2 m off the ground, 0.15 m to its side.
std::array<sh::BodyFoot, 2> gait(const sh::WalkingBody& b, double t) {
  std::array<sh::BodyFoot, 2> feet;
  for (int i = 0; i < 2; ++i) {
    const double up = std::max(0.0, std::sin(2 * 3.14159265 * (2 * t + 0.5 * i)));
    feet[size_t(i)] = {
        {float(b.at[0]), float(b.at[1] + 0.2 * up), float(b.at[2] + (i == 0 ? 0.15 : -0.15))},
        float(0.2 * up)};
  }
  return feet;
}

}  // namespace

TEST(each_foot_that_lands_is_a_step_where_it_lands) {
  std::array<sh::BodyFoot, 2> feet;
  const Walk w = walk(3, [&](sh::WalkingBody& b, double t) {
    b.at[0] = kRunMs * t;
    feet = gait(b, t);
    b.feet = feet;
  });
  CHECK(w.falls.size() >= 11 && w.falls.size() <= 12);  // two feet, two strides a second
  for (size_t i = 1; i < w.falls.size(); ++i)           // left and right in turn
    CHECK(w.falls[i].at[2] * w.falls[i - 1].at[2] < 0);
  CHECK(std::abs(w.falls.back().speed - kRunMs) < 0.2);
  CHECK(w.falls.back().fall == 0 && w.falls.back().way[0] > 0.99);
}

TEST(standing_still_steps_nowhere) {
  std::array<sh::BodyFoot, 2> feet;
  const Walk w = walk(3, [&](sh::WalkingBody& b, double t) {
    feet = gait(b, t);  // marching on the spot, shifting its weight
    b.feet = feet;
  });
  CHECK(w.falls.empty());
  CHECK(sh::on_foot(w.state, 7));
}

TEST(nothing_steps_in_the_air_and_a_fall_ends_in_one_landing) {
  std::array<sh::BodyFoot, 2> feet;
  const Walk w = walk(1.5, [&](sh::WalkingBody& b, double t) {
    b.at[0] = kRunMs * t;
    b.at[1] = std::max(0.0, 2 - 5 * t * t);  // from 2 m up, down at 0.63 s
    b.floor = b.at[1] <= 0.05;
    feet = gait(b, t);
    b.feet = feet;
  });
  CHECK(!w.falls.empty());
  CHECK(w.falls[0].fall > 5);
  CHECK(w.falls[0].at[0] > kRunMs * 0.6);
  for (size_t i = 1; i < w.falls.size(); ++i) CHECK(w.falls[i].fall == 0);
}

TEST(a_told_step_goes_before_the_pose) {
  std::array<sh::BodyFoot, 2> feet;
  const Walk w = walk(3, [&](sh::WalkingBody& b, double t) {
    b.at[0] = kRunMs * t;
    feet = gait(b, t);
    b.feet = feet;
    b.told = int(t / 0.3);  // the game's sounds, on a beat of their own
  });
  CHECK(w.falls.size() >= 9 && w.falls.size() <= 11);
}

TEST(a_person_with_no_feet_strides_and_a_thing_does_not) {
  const auto run = [](bool person) {
    return walk(3,
                [person](sh::WalkingBody& b, double t) {
                  b.at[0] = kRunMs * t;
                  b.person = person;
                })
        .falls.size();
  };
  CHECK(run(true) >= 8 && run(true) <= 11);  // about 2.4 m a stride
  CHECK(run(false) == 0);
}

TEST(a_person_who_glides_in_a_standing_pose_strides) {
  const std::array<sh::BodyFoot, 2> down{};
  const Walk w = walk(3, [&](sh::WalkingBody& b, double t) {
    b.at[0] = kRunMs * t;
    b.person = true;
    b.feet = down;
  });
  CHECK(w.falls.size() >= 8 && w.falls.size() <= 11);
}

TEST(put_somewhere_else_is_no_step) {
  const Walk w = walk(1, [](sh::WalkingBody& b, double t) { b.at[0] = t < 0.5 ? 0 : 500; });
  CHECK(w.falls.empty());
}
