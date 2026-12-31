// THE SCORE THAT RISES OVER A KILL IN QUAKE III ARENA, laid out: its digits in a row an eye
// reads from the left, its rise and its swing, its colour by the score and its end.
//
// ge:summary Test: Quake III's score plum: digits in order, the rise and swing, colours, the end
// ge:keywords test q3 plum score-plum q3_plum digits colour rise
// ge:skill render shooter testing
#include <cmath>
#include <cstdint>
#include <string>

#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/client/q3_plum.hpp"

namespace {

namespace sc = shooters_edge::client;
using ge::shooter::Vec3f;

bool near(float a, float b, float within = 1e-3f) { return std::fabs(a - b) <= within; }

// An eye south of the place, looking north: its left is the way of falling x.
constexpr Vec3f kEye{0, -100, 60};

}  // namespace

TEST(a_scores_digits_stand_in_a_row_read_from_the_eyes_left) {
  // Half through its life it is 60 units up, 10 to the eye's right of the place.
  const sc::Q3Plum plum = sc::q3_plum(25, {0, 0, 0}, 0.5f, kEye);
  CHECK(plum.count == 2u);
  CHECK(plum.digits[0].picture == 2 && plum.digits[1].picture == 5);
  CHECK(near(plum.digits[1].at.x, 10) && near(plum.digits[1].at.y, 0));
  CHECK(near(plum.digits[1].at.z, 60));
  // Each digit eight units from the next, the first the furthest to the left.
  CHECK(near(plum.digits[0].at.x, 2) && near(plum.digits[0].at.z, 60));

  const sc::Q3Plum three = sc::q3_plum(105, {0, 0, 0}, 0.5f, kEye);
  CHECK(three.count == 3u);
  CHECK(three.digits[0].picture == 1 && three.digits[1].picture == 0 &&
        three.digits[2].picture == 5);
  CHECK(near(three.digits[0].at.x, 10 - 12) && near(three.digits[2].at.x, 10 + 4));

  // A score below nothing: a minus sign first.
  const sc::Q3Plum less = sc::q3_plum(-3, {0, 0, 0}, 0.5f, kEye);
  CHECK(less.count == 2u && less.digits[0].picture == sc::kQ3PlumMinus);
  CHECK(less.digits[1].picture == 3);
  const sc::Q3Plum least = sc::q3_plum(INT32_MIN, {0, 0, 0}, 0.5f, kEye);
  CHECK(least.count == 11u && least.digits[0].picture == sc::kQ3PlumMinus);
  CHECK(least.digits[1].picture == 2 && least.digits[10].picture == 8);
  CHECK(sc::q3_plum(0, {0, 0, 0}, 0.5f, kEye).count == 1u);
  CHECK(std::string(sc::q3_plum_picture(7)) == "gfx/2d/numbers/seven_32b");
  CHECK(std::string(sc::q3_plum_picture(sc::kQ3PlumMinus)) == "gfx/2d/numbers/minus_32b");
}

TEST(a_score_rises_a_hundred_units_and_swings_once) {
  const auto last = [](float age) { return sc::q3_plum(1, {0, 0, 0}, age, kEye).digits[0].at; };
  // New: 10 up and 10 to the right; a quarter on, 30 to the right; three quarters, 10 left.
  CHECK(near(last(0).z, 10) && near(last(0).x, 10 - 4, 0.01f));
  CHECK(near(last(0.25f).z, 35) && near(last(0.25f).x, 30 - 4, 0.01f));
  CHECK(near(last(0.75f).z, 85) && near(last(0.75f).x, -10 - 4, 0.01f));
  CHECK(near(last(1).z, 110) && near(last(1).x, 10 - 4, 0.01f));
}

TEST(a_scores_colour_is_by_its_size_and_it_clears_over_its_last_quarter) {
  const auto colour = [](int32_t score, float age) {
    return sc::q3_plum(score, {0, 0, 0}, age, kEye).rgba;
  };
  CHECK((colour(1, 0) == std::array<uint8_t, 4>{255, 255, 255, 255}));
  CHECK((colour(0, 0) == std::array<uint8_t, 4>{255, 255, 255, 255}));
  CHECK((colour(2, 0) == std::array<uint8_t, 4>{0, 255, 0, 255}));
  CHECK((colour(9, 0) == std::array<uint8_t, 4>{0, 255, 0, 255}));
  CHECK((colour(10, 0) == std::array<uint8_t, 4>{255, 255, 0, 255}));
  CHECK((colour(20, 0) == std::array<uint8_t, 4>{0, 0, 255, 255}));
  CHECK((colour(50, 0) == std::array<uint8_t, 4>{255, 0, 255, 255}));
  CHECK((colour(-1, 0) == std::array<uint8_t, 4>{255, 17, 17, 255}));
  CHECK(colour(5, 0.75f)[3] == 255);
  CHECK(colour(5, 0.875f)[3] == 127);
  CHECK(colour(5, 1)[3] == 0);
}

TEST(an_eye_too_near_a_score_sees_none) {
  // Half through, for an eye due south of the place: the score is at (10, 0, 60).
  CHECK(sc::q3_plum(25, {0, 0, 0}, 0.5f, {0, -15, 60}).count == 0u);
  CHECK(sc::q3_plum(25, {0, 0, 0}, 0.5f, {0, -18, 60}).count == 2u);
}
