// WHOLE-NUMBER ARITHMETIC: a fixed-point number and an angle, each one 32-bit integer, for a
// simulation that is defined in integers. The same inputs give the same bits on every compiler and
// every CPU, with no floating point in a sum, a product, a quotient or a turn. Each is a type of
// its own, so a distance is never added to an angle by accident; `raw` is the integer itself.
//
// `Fixed` has 16 bits of fraction: raw 65536 is 1, the step is 1/65536, and it holds -32768 up to
// just under 32768.
//
//   a + b, a - b, -a      wrap modulo 2^32, always
//   mul(a, b, over)       the 64-bit product, rounded DOWN to a step (toward -infinity)
//   div(a, b, over)       the 64-bit quotient, rounded TOWARD ZERO
//   fixed_of(n, over)     a whole number
//   fixed_near(x, over)   a double, to the nearest step, halves toward +infinity; NaN is 0
//   floor_of(a)           the whole number at or below
//   to_double(a)          exact
//   to_string, read_fixed every step in decimal without loss (at most 16 places)
//
// WHAT DOES NOT FIT is the caller's choice, named at each call (`Over`), so nobody meets a rule by
// surprise:
//
//   Over::wrap   keep the low 32 bits. A division by zero has none to keep: it is 0
//   Over::hold   the largest or the smallest value, by the sign the true result has. A division by
//                zero takes its sign from the dividend, and 0 / 0 is the largest
//
// `Turn` is an angle: a full turn is 2^32, so it wraps by itself and every direction is as finely
// divided as every other. a + b, a - b and -a are turns; `turn_from(a, b)` is the SMALLER turn that
// takes a to b, signed, in (-2^31, 2^31] (a half turn is positive, as in core::angle_diff), in 64
// bits so that it can be negated and compared freely. Degrees are exact both ways; radians come
// back to the same turn. NaN and the infinities are turn 0. There is no sine table: a game that
// needs its sines exact hands in its own.
//
// ge:summary Whole-number arithmetic: 16.16 fixed-point numbers and angles that wrap at 2^32
// ge:keywords fixed fixed-point 16.16 integer whole-number arithmetic overflow saturate wrap hold
// ge:keywords mul div quotient product fixed_of fixed_near floor_of read_fixed divide-by-zero
// ge:keywords turn binary-angle bam angle degrees radians turn_from turn_of_degrees turn_of_radians
// ge:skill determinism
// ge:test tests/core_fixed_point_test.cpp
#pragma once

#include <compare>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include "core/math.hpp"
#include "core/num.hpp"

namespace ge::core {

struct Fixed {
  int32_t raw = 0;  // 1/65536ths
  friend constexpr bool operator==(Fixed, Fixed) = default;
  friend constexpr auto operator<=>(Fixed, Fixed) = default;
  template <class Io>
  friend void describe(Io& io, Fixed& v) {
    io(v.raw);
  }
};

struct Turn {
  uint32_t raw = 0;  // 2^32 a full turn
  friend constexpr bool operator==(Turn, Turn) = default;
  template <class Io>
  friend void describe(Io& io, Turn& v) {
    io(v.raw);
  }
};

// What a result that does not fit becomes (see the header).
enum class Over : uint8_t { wrap, hold };

inline constexpr int kFixedBits = 16;
inline constexpr Fixed kFixedOne{1 << kFixedBits};
inline constexpr Fixed kFixedMax{std::numeric_limits<int32_t>::max()};
inline constexpr Fixed kFixedMin{std::numeric_limits<int32_t>::min()};
inline constexpr Turn kQuarterTurn{0x40000000u};
inline constexpr Turn kHalfTurn{0x80000000u};

// A count of steps brought into a Fixed by `over`.
constexpr Fixed fixed_fit(int64_t steps, Over over) {
  if (over == Over::hold) {
    if (steps > kFixedMax.raw) return kFixedMax;
    if (steps < kFixedMin.raw) return kFixedMin;
  }
  return {static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(steps)))};
}

constexpr Fixed operator+(Fixed a, Fixed b) {
  return {static_cast<int32_t>(static_cast<uint32_t>(a.raw) + static_cast<uint32_t>(b.raw))};
}
constexpr Fixed operator-(Fixed a, Fixed b) {
  return {static_cast<int32_t>(static_cast<uint32_t>(a.raw) - static_cast<uint32_t>(b.raw))};
}
constexpr Fixed operator-(Fixed a) { return Fixed{} - a; }
constexpr Fixed& operator+=(Fixed& a, Fixed b) { return a = a + b; }
constexpr Fixed& operator-=(Fixed& a, Fixed b) { return a = a - b; }

constexpr Fixed mul(Fixed a, Fixed b, Over over) {
  return fixed_fit((int64_t{a.raw} * b.raw) >> kFixedBits, over);
}

constexpr Fixed div(Fixed a, Fixed b, Over over) {
  if (b.raw == 0) {
    if (over == Over::wrap) return {};
    return a.raw < 0 ? kFixedMin : kFixedMax;
  }
  return fixed_fit(int64_t{a.raw} * kFixedOne.raw / b.raw, over);
}

constexpr Fixed fixed_of(int32_t whole, Over over) {
  return fixed_fit(int64_t{whole} * kFixedOne.raw, over);
}
constexpr int32_t floor_of(Fixed a) { return a.raw >> kFixedBits; }

inline Fixed fixed_near(double x, Over over) {
  const double steps = num::round(x * 65536.0);
  if (over == Over::hold) {
    if (steps >= 2147483647.0) return kFixedMax;
    if (steps <= -2147483648.0) return kFixedMin;
  }
  return {num::to_int32(steps)};
}
constexpr double to_double(Fixed a) { return a.raw / 65536.0; }

// The exact decimal, no more places than it needs: "1", "-0.5", "0.0000152587890625".
std::string to_string(Fixed a);
// A decimal ("12", "-0.25", ".5"), to the nearest step, halves away from zero; places past the
// 16th do not count. False, and `out` untouched, for any other text and for a number that does not
// fit.
bool read_fixed(std::string_view text, Fixed& out);

constexpr Turn operator+(Turn a, Turn b) { return {a.raw + b.raw}; }
constexpr Turn operator-(Turn a, Turn b) { return {a.raw - b.raw}; }
constexpr Turn operator-(Turn a) { return {0u - a.raw}; }
constexpr Turn& operator+=(Turn& a, Turn b) { return a = a + b; }
constexpr Turn& operator-=(Turn& a, Turn b) { return a = a - b; }

constexpr int64_t turn_from(Turn a, Turn b) {
  const int64_t d = (b - a).raw;
  return d > int64_t{kHalfTurn.raw} ? d - (int64_t{1} << 32) : d;
}

// The nearest turn to an angle `x` of which `full` make a turn.
inline Turn turn_of(double x, double full) {
  return {num::to_uint32(num::round(num::mod(x, full) / full * 4294967296.0))};
}
inline Turn turn_of_degrees(double deg) { return turn_of(deg, 360.0); }
inline Turn turn_of_radians(double rad) { return turn_of(rad, kTau); }

// In [0, 360) and [0, tau).
constexpr double degrees_of(Turn a) { return a.raw * 360.0 / 4294967296.0; }
constexpr double radians_of(Turn a) { return a.raw / 4294967296.0 * kTau; }

}  // namespace ge::core
