// The generation's numbers (kits/gen1/numbers.hpp): the sine and slope tables and the list of
// chance hold the bits that recordings of the time were made on, and the quotient, the angle and
// the quick distance keep their known faults.
//
// ge:summary Tests the sine, slope and chance tables to the bit, and the faults that are kept
// ge:keywords test gen1 numbers sine cosine table digest chance angle quotient distance faults
// ge:skill gen1 testing determinism
#include <cstdint>
#include <span>

#include "check.hpp"
#include "gen1/numbers.hpp"
#include "gen1/plan.hpp"

namespace g1 = ge::gen1;
using g1::Fixed;
using g1::from_units;

namespace {

// FNV-1a 64 of a table's numbers, each by its low byte first.
template <class T>
uint64_t digest(std::span<const T> table) {
  uint64_t h = 0xcbf29ce484222325u;
  for (const T v : table) {
    for (int shift = 0; shift < 32; shift += 8) {
      h = (h ^ ((uint32_t(v) >> shift) & 255u)) * 0x100000001b3u;
    }
  }
  return h;
}

constexpr uint32_t kEighth = 1u << 29, kQuarter = 1u << 30;

}  // namespace

TEST(the_tables_hold_their_bits) {
  CHECK(g1::sine_table().size() == 10240 && g1::slope_angles().size() == 2049);
  CHECK_MSG(digest(g1::sine_table()) == 0xadd266f0cb7b06b6u, "a sine of the table moved");
  CHECK_MSG(digest(g1::slope_angles()) == 0x56213612f87a0f4au, "an angle of the slope table moved");
  CHECK(g1::slope_angles()[1] == 333772 && g1::slope_angles()[2048] == kEighth);
}

TEST(a_direction_is_worth_the_sine_at_its_steps_middle) {
  CHECK(g1::sine({0}).raw == 25 && g1::cosine({0}).raw == 65535);
  CHECK(g1::sine({(1u << 19) - 1}) == g1::sine({0}) && g1::sine({1u << 19}) != g1::sine({0}));
  CHECK(g1::sine({2 * kQuarter}).raw == -25 && g1::cosine({kQuarter}).raw == -25);
}

TEST(a_quotient_is_held_at_its_limit_early) {
  const Fixed one = from_units(1);
  CHECK(g1::quotient(from_units(16383), one) == from_units(16383));
  CHECK(g1::quotient(from_units(16384), one).raw == INT32_MAX);
  CHECK(g1::quotient(from_units(-16384), one).raw == INT32_MIN);
  CHECK(g1::quotient({0}, {0}).raw == INT32_MAX);
  CHECK(g1::quotient({-1}, from_units(2)).raw == 0);  // cut toward zero
}

TEST(an_angle_is_coarse_near_and_wrong_far) {
  const Fixed far = from_units(1000);
  CHECK(g1::angle_to(far, {0}).raw == 0);
  CHECK(g1::angle_to(far, far).raw - kEighth + 1 <= 1);
  CHECK(g1::angle_to({0}, far).raw - kQuarter + 1 <= 1);
  CHECK(g1::angle_to({511}, {0}).raw == kEighth);  // nearer than 1/128: an eighth, whichever way
  const uint32_t right = g1::angle_to(from_units(16000), from_units(8191)).raw;
  const uint32_t wrong = g1::angle_to(from_units(16000), from_units(8192)).raw;
  CHECK(right > kEighth / 2 && wrong < kEighth / 100);
}

TEST(a_quick_distance_is_the_longer_and_half_the_shorter) {
  CHECK(g1::rough_distance(from_units(-30), from_units(40)) == from_units(55));
  CHECK(g1::rough_distance(from_units(40), {0}) == from_units(40));
}

TEST(what_is_only_seen_never_moves_what_is_played) {
  g1::Chance chance, alone;
  uint64_t h = 0;
  for (int i = 0; i < 256; ++i) {
    chance.look();
    const int got = chance.play();
    CHECK(got == alone.play());
    h = h * 31 + uint64_t(got);
  }
  CHECK_MSG(h == 0x8957ca973b4a3b2au, "the list of chance moved");
  CHECK(chance.play_place() == 0);  // round once
  CHECK(alone.look() == g1::Chance{}.look());
  chance.play();
  chance.reset();
  CHECK(chance.play_place() == 0);
}
