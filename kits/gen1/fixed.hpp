// WHOLE-NUMBER PLACES: 16.16 fixed point, the arithmetic the generation's games run on. A value
// is a 32-bit integer of 65536ths of a unit, so a game gives the same bits on every machine.
// Sums wrap round as the hardware's do; a product is rounded down and cut to 32 bits.
//
// To be replaced: whole-number arithmetic is any game's, and this file goes when the engine has
// its own (M61ai). Only what the map reader needs is here, so add nothing.
//
// ge:summary 16.16 fixed point: units to fixed, sums that wrap, products
// ge:keywords fixed fixed-point fraction unit integer wrap overflow multiply
// ge:keywords from_units wrap_add fixed_mul
// ge:skill gen1 determinism
// ge:test tests/gen1_tree_test.cpp
#pragma once

#include <cstdint>

namespace ge::gen1 {

using Fixed = int32_t;

inline constexpr int kFixedBits = 16;
inline constexpr Fixed kUnit = 1 << kFixedBits;

constexpr Fixed from_units(int units) { return Fixed(uint32_t(units) << kFixedBits); }
constexpr double to_units(Fixed f) { return double(f) / double(kUnit); }

constexpr Fixed wrap_add(Fixed a, Fixed b) { return Fixed(uint32_t(a) + uint32_t(b)); }
constexpr Fixed wrap_sub(Fixed a, Fixed b) { return Fixed(uint32_t(a) - uint32_t(b)); }

constexpr Fixed fixed_mul(Fixed a, Fixed b) {
  return Fixed(uint32_t(uint64_t((int64_t{a} * int64_t{b}) >> kFixedBits)));
}

}  // namespace ge::gen1
