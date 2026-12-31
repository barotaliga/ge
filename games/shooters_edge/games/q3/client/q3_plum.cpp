// The score that rises over a kill in Quake III Arena: q3_plum.hpp.
//
// ge:summary Quake III's score plum: the rise and sway, the digits in a row, the colour by score
// ge:keywords q3 plum score-plum q3-plum digits rise sway colour
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_plum_test.cpp
#include "shooters_edge/games/q3/client/q3_plum.hpp"

#include <algorithm>
#include <cstdint>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace {

using ge::shooter::Vec3f;

constexpr double kTurn = 2.0 * 3.14159265358979323846;
constexpr float kOverWhenGone = 110, kRises = 100;  // units over where it was scored
constexpr float kSways = 10;                        // to each side
constexpr float kTooNear = 20;                      // an eye this near sees none
constexpr float kClearsOver = 0.25f;                // the last share of its life

constexpr const char* kPictures[kQ3PlumPictures] = {
    "gfx/2d/numbers/zero_32b",  "gfx/2d/numbers/one_32b",   "gfx/2d/numbers/two_32b",
    "gfx/2d/numbers/three_32b", "gfx/2d/numbers/four_32b",  "gfx/2d/numbers/five_32b",
    "gfx/2d/numbers/six_32b",   "gfx/2d/numbers/seven_32b", "gfx/2d/numbers/eight_32b",
    "gfx/2d/numbers/nine_32b",  "gfx/2d/numbers/minus_32b",
};

// A score's colour: the least score of each band, the highest band first.
struct Band {
  int32_t from;
  uint8_t rgb[3];
};
constexpr Band kBands[] = {
    {50, {255, 0, 255}}, {20, {0, 0, 255}},    {10, {255, 255, 0}},
    {2, {0, 255, 0}},    {0, {255, 255, 255}},
};
constexpr uint8_t kBelowNothing[3] = {255, 17, 17};

}  // namespace

const char* q3_plum_picture(uint8_t picture) { return kPictures[picture % kQ3PlumPictures]; }

Q3Plum q3_plum(int32_t score, const Vec3f& from, float age, const Vec3f& eye) {
  Q3Plum plum;
  const float left = std::clamp(1.0f - age, 0.0f, 1.0f);
  Vec3f middle = from;
  middle.z += kOverWhenGone - kRises * left;
  Vec3f side = ge::shooter::cross(eye - middle, {0, 0, 1});
  ge::shooter::normalize(side);
  const auto swing = float(ge::core::libm::sin(double(left) * kTurn));
  middle = ge::shooter::mad(middle, kSways * (2.0f * swing - 1.0f), side);
  if (ge::shooter::length(middle - eye) < kTooNear) return plum;

  const uint8_t* rgb = kBelowNothing;
  if (score >= 0) {
    for (const Band& band : kBands) {
      if (score >= band.from) {
        rgb = band.rgb;
        break;
      }
    }
  }
  const float solid = left < kClearsOver ? left / kClearsOver : 1.0f;
  plum.rgba = {rgb[0], rgb[1], rgb[2], uint8_t(255.0f * solid)};

  // The digits from the last back to the first, then the sign: the row is filled from its end.
  uint8_t backwards[kQ3PlumMost];
  uint32_t count = 0;
  int64_t rest = score < 0 ? -int64_t(score) : int64_t(score);
  do {
    backwards[count++] = uint8_t(rest % 10);
    rest /= 10;
  } while (rest != 0);
  if (score < 0) backwards[count++] = kQ3PlumMinus;
  plum.count = count;
  const float pitch = 2.0f * kQ3PlumDigitHalf;
  for (uint32_t n = 0; n < count; ++n) {
    plum.digits[n].picture = backwards[count - 1 - n];
    plum.digits[n].at = ge::shooter::mad(middle, (float(count) * 0.5f - float(n)) * pitch, side);
  }
  return plum;
}

}  // namespace shooters_edge::client
