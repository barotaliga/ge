// The list of chance's numbers, for numbers.cpp alone: everything else asks `Chance`.
//
// ge:summary Declares the 256 numbers behind the generation's list of chance
// ge:keywords chance random table recording constant
// ge:skill gen1 determinism
// ge:test tests/gen1_numbers_test.cpp
#pragma once

#include <array>
#include <cstdint>

namespace ge::gen1 {

extern const std::array<uint8_t, 256> kChanceTable;

}  // namespace ge::gen1
