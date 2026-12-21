// THE sRGB CURVE, once for the first-person games' code: a stored colour (a palette entry, a
// texel, a setting typed as its author saw it) to linear light and back. Every place that mixes
// or averages colours does it in linear light and goes through here, so two of them cannot differ
// by a constant, and the power is the engine's own (the same bits on every platform).
//
// The curve is the standard's: a straight toe below `kSrgb.toe`, a power above it. Its
// numbers are in one table (`kSrgb`); the two functions are the standard's formula read off it.
//
// ge:summary The sRGB curve for the first-person games: a stored colour to linear light and back
// ge:keywords brush srgb linear-light srgb_decode srgb_encode gamma colour-curve transfer
// ge:skill brush render
// ge:test tests/brush_srgb_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "core/libm/libm.hpp"

namespace ge::brush {

struct SrgbCurve {
  double toe;        // the stored value at which the toe ends
  double toe_slope;  // stored over linear along the toe
  double offset;     // the power part's offset
  double scale;      // 1 + offset, as the standard writes it
  double power;
  double linear_toe;  // the toe's end in linear light
};
inline constexpr SrgbCurve kSrgb = {0.04045, 12.92, 0.055, 1.055, 2.4, 0.0031308};

// A stored colour (0..1) in linear light. Not clamped: a caller that may hold more clamps first.
inline double srgb_decode(double stored) {
  if (stored <= kSrgb.toe) return stored / kSrgb.toe_slope;
  return core::libm::pow((stored + kSrgb.offset) / kSrgb.scale, kSrgb.power);
}
// A stored byte in linear light: the curve above at each of the 256 values, worked out once, so
// a loop over a picture's texels costs a load a channel and not a power (the same bits).
inline double srgb_decode(uint8_t stored) {
  static const std::array<double, 256> table = [] {
    std::array<double, 256> t{};
    for (int i = 0; i < 256; ++i) t[size_t(i)] = srgb_decode(i / 255.0);
    return t;
  }();
  return table[stored];
}

// Linear light (0..1) as it is stored.
inline double srgb_encode(double linear) {
  if (linear <= kSrgb.linear_toe) return linear * kSrgb.toe_slope;
  return kSrgb.scale * core::libm::pow(linear, 1 / kSrgb.power) - kSrgb.offset;
}

}  // namespace ge::brush
