// tests/brush_srgb_test.cpp: the sRGB curve the first-person games share: its ends, the toe's
// join, a byte against a fraction, and a colour stored and read back.
//
// ge:summary Tests for the first-person games' sRGB curve: ends, the toe's join, the round trip
// ge:keywords test brush srgb srgb_decode srgb_encode linear-light
// ge:skill brush testing
#include <cmath>
#include <cstdint>

#include "brush/srgb.hpp"
#include "check.hpp"

namespace {

namespace gb = ge::brush;

TEST(the_ends_stay_where_they_are) {
  CHECK(gb::srgb_decode(0.0) == 0.0);
  CHECK(std::abs(gb::srgb_decode(1.0) - 1.0) < 1e-12);
  CHECK(gb::srgb_encode(0.0) == 0.0);
  CHECK(std::abs(gb::srgb_encode(1.0) - 1.0) < 1e-12);
}

TEST(the_curve_rises_and_joins_at_the_toe) {
  double last = -1;
  for (int step = 0; step <= 1000; step++) {
    const double linear = gb::srgb_decode(step / 1000.0);
    CHECK(linear > last);
    last = linear;
  }
  const double below = gb::srgb_decode(gb::kSrgb.toe),
               above = gb::srgb_decode(gb::kSrgb.toe + 1e-9);
  CHECK(std::abs(above - below) < 1e-6);
}

TEST(a_byte_is_its_fraction) {
  for (int v = 0; v < 256; v++)
    CHECK(gb::srgb_decode(static_cast<uint8_t>(v)) == gb::srgb_decode(v / 255.0));
  CHECK(gb::srgb_decode(static_cast<uint8_t>(128)) < 0.25);  // mid grey is dark in linear light
}

TEST(a_colour_stored_reads_back) {
  for (int step = 0; step <= 100; step++) {
    const double linear = step / 100.0;
    CHECK(std::abs(gb::srgb_decode(gb::srgb_encode(linear)) - linear) < 1e-4);
  }
}

}  // namespace
