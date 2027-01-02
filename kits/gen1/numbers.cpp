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

constexpr std::array<uint8_t, 256> kChances = {
    0,   8,   109, 220, 222, 241, 149, 107, 75,  248, 254, 140, 16,  66,  74,  21,  211, 47,  80,
    242, 154, 27,  205, 128, 161, 89,  77,  36,  95,  110, 85,  48,  212, 140, 211, 249, 22,  79,
    200, 50,  28,  188, 52,  140, 202, 120, 68,  145, 62,  70,  184, 190, 91,  197, 152, 224, 149,
    104, 25,  178, 252, 182, 202, 182, 141, 197, 4,   81,  181, 242, 145, 42,  39,  227, 156, 198,
    225, 193, 219, 93,  122, 175, 249, 0,   175, 143, 70,  239, 46,  246, 163, 53,  163, 109, 168,
    135, 2,   235, 25,  92,  20,  145, 138, 77,  69,  166, 78,  176, 173, 212, 166, 113, 94,  161,
    41,  50,  239, 49,  111, 164, 70,  60,  2,   37,  171, 75,  136, 156, 11,  56,  42,  146, 138,
    229, 73,  146, 77,  61,  98,  196, 135, 106, 63,  197, 195, 86,  96,  203, 113, 101, 170, 247,
    181, 113, 80,  250, 108, 7,   255, 237, 129, 226, 79,  107, 112, 166, 103, 241, 24,  223, 239,
    120, 198, 58,  60,  82,  128, 3,   184, 66,  143, 224, 145, 224, 81,  206, 163, 45,  63,  90,
    168, 114, 59,  33,  159, 95,  28,  139, 123, 98,  125, 196, 15,  70,  194, 253, 54,  14,  109,
    226, 71,  17,  161, 93,  186, 87,  244, 138, 20,  52,  123, 251, 26,  36,  17,  46,  52,  231,
    232, 76,  31,  221, 84,  37,  216, 165, 212, 106, 197, 242, 98,  43,  39,  175, 254, 145, 190,
    84,  118, 222, 187, 136, 120, 163, 236, 249,
};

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

int Chance::play() { return kChances[++play_]; }
int Chance::look() { return kChances[++look_]; }

}  // namespace ge::gen1
