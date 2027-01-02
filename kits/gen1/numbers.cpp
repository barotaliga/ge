// The tables behind numbers.hpp, worked out on the first use with the engine's own sine and arc
// tangent, so they are the same bits everywhere. The steps through single precision and the short
// pi decide the last bit of some entries: tests/gen1_numbers_test.cpp holds both tables whole.
//
// ge:summary Builds the sine and slope tables and holds the list of chance
// ge:keywords table sine arc-tangent single-precision pi octant random-list
// ge:skill gen1 determinism
// ge:test tests/gen1_numbers_test.cpp
#include "gen1/numbers.hpp"

#include <algorithm>
#include <array>

#include "core/libm/libm.hpp"
#include "gen1/chance_table.hpp"

namespace ge::gen1 {

namespace {

constexpr double kShortPi = 3.141592657;
constexpr size_t kSines = kTurnSteps + kTurnSteps / 4;
constexpr uint32_t kSlopes = 2048;

std::array<int32_t, kSines> make_sines() {
  std::array<int32_t, kSines> out{};
  for (size_t i = 0; i < kSines; ++i) {
    const auto middle = static_cast<float>((double(i) + 0.5) * kShortPi * 2 / kTurnSteps);
    out[i] = static_cast<int32_t>(core::libm::sin(double{middle}) * 65536.0);
  }
  return out;
}

std::array<uint32_t, kSlopes + 1> make_slope_angles() {
  std::array<uint32_t, kSlopes + 1> out{};
  for (size_t i = 0; i <= kSlopes; ++i) {
    const double part = core::libm::atan(double(i) / kSlopes) / (kShortPi * 2);
    out[i] = static_cast<uint32_t>(static_cast<float>(part * 4294967296.0));
  }
  return out;
}

const std::array<int32_t, kSines>& sines() {
  static const std::array<int32_t, kSines> table = make_sines();
  return table;
}

// The angle whose slope is `small` over `large`, up to an eighth of a turn.
Turn flat_angle(uint32_t small, uint32_t large) {
  if (large < 512) return {slope_angles()[kSlopes]};
  return {slope_angles()[std::min((small << 3) / (large >> 8), kSlopes)]};
}

constexpr uint32_t unsigned_size(Fixed a) { return static_cast<uint32_t>(size_of(a).raw); }

}  // namespace

std::span<const int32_t> sine_table() { return sines(); }
std::span<const uint32_t> slope_angles() {
  static const std::array<uint32_t, kSlopes + 1> table = make_slope_angles();
  return table;
}

Fixed sine_at(uint32_t step) { return {sines()[step]}; }
Fixed cosine(Turn a) { return {sines()[turn_step(a) + kTurnSteps / 4]}; }

Fixed quotient(Fixed a, Fixed b) {
  if (unsigned_size(a) >> 14 >= unsigned_size(b)) {
    return (a.raw < 0) != (b.raw < 0) ? core::kFixedMin : core::kFixedMax;
  }
  return core::div(a, b, core::Over::wrap);
}

Turn angle_to(Fixed dx, Fixed dy) {
  if (dx.raw == 0 && dy.raw == 0) return {};
  const uint32_t across = unsigned_size(dx), up = unsigned_size(dy);
  const bool flat = across > up;
  const Turn off = flat ? flat_angle(up, across) : flat_angle(across, up);
  // From the axis the direction is nearest to, turned by `off` to one side of it. Turning to the
  // right of north, and short of west and south's far side, loses one step.
  constexpr Turn kOneStep{1};
  const bool east = dx.raw >= 0, north = dy.raw >= 0;
  if (flat) {
    const Turn axis = east ? Turn{} : core::kHalfTurn;
    if (east == north) return axis + off;
    return east ? axis - off : axis - kOneStep - off;
  }
  const Turn axis = north ? core::kQuarterTurn : core::kHalfTurn + core::kQuarterTurn;
  return east == north ? axis - kOneStep - off : axis + off;
}

Fixed rough_distance(Fixed dx, Fixed dy) {
  const Fixed across = size_of(dx), up = size_of(dy);
  return across + up - Fixed{std::min(across, up).raw >> 1};
}

int Chance::play() { return kChanceTable[++play_]; }
int Chance::look() { return kChanceTable[++look_]; }

}  // namespace ge::gen1
