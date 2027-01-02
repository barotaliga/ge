// engine/core/fixed_point.hpp: each rule at its edges by values worked out by hand, and a table of
// bits over the edges and a spread of words (tests/golden/core_fixed_point.txt, the engine's own
// record: `make ge ARGS="golden write core_fixed_point_test"` rewrites it, and the PR says why).
//
// ge:summary Golden and edge test: fixed-point numbers and whole-number angles
// ge:keywords test golden fixed fixed-point turn angle overflow wrap hold divide-by-zero
// ge:skill testing determinism
#include "core/fixed_point.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "golden.hpp"

using namespace ge::core;

namespace {

constexpr const char* kGolden = "tests/golden/core_fixed_point.txt";
constexpr int32_t kMax = std::numeric_limits<int32_t>::max();
constexpr int32_t kMin = std::numeric_limits<int32_t>::min();
constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNan = std::numeric_limits<double>::quiet_NaN();

bool golden_write() {
#ifdef _WIN32
  char* v = nullptr;
  size_t n = 0;
  const bool set = _dupenv_s(&v, &n, "GE_GOLDEN_WRITE") == 0 && v != nullptr;
  std::free(v);
  return set;
#else
  return std::getenv("GE_GOLDEN_WRITE") != nullptr;
#endif
}

uint64_t bits(double v) {
  uint64_t u = 0;
  std::memcpy(&u, &v, sizeof u);
  return u;
}

// The edges, then words spread over all 32 bits, every third one small.
std::vector<uint32_t> words() {
  std::vector<uint32_t> out = {0,          1,          0xffffffffu, 0x7fffffffu, 0x80000000u,
                               0x80000001, 0x00010000, 0xffff0000u, 0x00008000,  0xffff8000u,
                               0x0000ffff, 0x40000000, 0xc0000000u, 0x00b504f3,  0x00b504f4};
  uint32_t h = 0x9e3779b9u;
  for (int i = 0; i < 21; i++) {
    h = h * 1664525u + 1013904223u;
    out.push_back(i % 3 == 0 ? static_cast<uint32_t>(static_cast<int32_t>(h) >> 12) : h);
  }
  return out;
}

std::vector<uint64_t> row_of(uint32_t x, uint32_t y) {
  const Fixed a{static_cast<int32_t>(x)}, b{static_cast<int32_t>(y)};
  const Turn s{x}, t{y};
  const auto u = [](Fixed f) { return uint64_t{static_cast<uint32_t>(f.raw)}; };
  return {x, y, u(a + b), u(a - b), u(mul(a, b, Over::wrap)), u(mul(a, b, Over::hold)),
          u(div(a, b, Over::wrap)), u(div(a, b, Over::hold)), static_cast<uint32_t>(floor_of(a)),
          bits(to_double(a)), static_cast<uint64_t>(turn_from(s, t)), bits(degrees_of(s)),
          bits(radians_of(s)),
          // Doubles far from one turn and from what a Fixed holds.
          u(fixed_near(to_double(a) * 1.7, Over::wrap)),
          u(fixed_near(to_double(a) * 1.7, Over::hold)), turn_of_degrees(to_double(b)).raw,
          turn_of_radians(to_double(b)).raw};
}

}  // namespace

TEST(fixed_point_matches_golden) {
  std::vector<std::vector<uint64_t>> got;
  const std::vector<uint32_t> w = words();
  for (uint32_t x : w) {
    for (uint32_t y : w) got.push_back(row_of(x, y));
  }
  if (golden_write()) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# a b add sub mul.wrap mul.hold div.wrap div.hold floor double turn_from degrees "
           "radians near.wrap near.hold of_degrees of_radians\n";
    for (const auto& row : got) {
      for (size_t i = 0; i < row.size(); i++) {
        char word[24];
        std::snprintf(word, sizeof word, "%llx", static_cast<unsigned long long>(row[i]));
        out << (i ? " " : "") << word;
      }
      out << "\n";
    }
    return;
  }
  CHECK(ge::test::golden_rows(kGolden) == got);
}

TEST(fixed_sums_wrap) {
  CHECK(kFixedMax + Fixed{1} == kFixedMin);
  CHECK(kFixedMin - Fixed{1} == kFixedMax);
  CHECK(-kFixedMin == kFixedMin);
  Fixed a = kFixedOne;
  a += kFixedOne;
  CHECK(a.raw == 0x20000);
  a -= Fixed{1};
  CHECK(a.raw == 0x1ffff);
  CHECK(kFixedMin < -kFixedOne && Fixed{} < kFixedOne);
}

TEST(fixed_product_rounds_down_and_overflows_as_asked) {
  CHECK(mul(Fixed{0x18000}, Fixed{0x28000}, Over::hold).raw == 0x3c000);  // 1.5 * 2.5
  CHECK(mul(Fixed{1}, Fixed{1}, Over::hold).raw == 0);
  CHECK(mul(Fixed{-1}, Fixed{1}, Over::hold).raw == -1);
  CHECK(mul(kFixedMin, kFixedOne, Over::hold) == kFixedMin);  // fits exactly
  CHECK(mul(kFixedMin, -kFixedOne, Over::hold) == kFixedMax);
  CHECK(mul(kFixedMin, -kFixedOne, Over::wrap) == kFixedMin);
  CHECK(mul(kFixedMin, kFixedMin, Over::hold) == kFixedMax);
  CHECK(mul(kFixedMin, kFixedMin, Over::wrap).raw == 0);  // 2^46: no low bits
  CHECK(mul(kFixedMax, kFixedMin, Over::hold) == kFixedMin);
}

TEST(fixed_quotient_rounds_to_zero_and_overflows_as_asked) {
  CHECK(div(kFixedOne, Fixed{0x30000}, Over::hold).raw == 21845);  // a third, cut
  CHECK(div(-kFixedOne, Fixed{0x30000}, Over::hold).raw == -21845);
  CHECK(div(kFixedMin, -kFixedOne, Over::hold) == kFixedMax);
  CHECK(div(kFixedMin, -kFixedOne, Over::wrap) == kFixedMin);
  CHECK(div(kFixedMin, kFixedOne, Over::hold) == kFixedMin);
  CHECK(div(kFixedOne, Fixed{1}, Over::hold) == kFixedMax);  // 2^32 steps
  CHECK(div(kFixedOne, Fixed{1}, Over::wrap).raw == 0);
  CHECK(div(kFixedOne, Fixed{-1}, Over::hold) == kFixedMin);
  CHECK(div(kFixedOne, Fixed{}, Over::hold) == kFixedMax);
  CHECK(div(-kFixedOne, Fixed{}, Over::hold) == kFixedMin);
  CHECK(div(Fixed{}, Fixed{}, Over::hold) == kFixedMax);
  CHECK(div(kFixedOne, Fixed{}, Over::wrap).raw == 0);
}

TEST(fixed_to_and_from_whole_numbers_and_doubles) {
  CHECK(fixed_of(-3, Over::hold).raw == -3 * 65536);
  CHECK(fixed_of(32767, Over::hold).raw == 0x7fff0000);
  CHECK(fixed_of(32768, Over::hold) == kFixedMax);
  CHECK(fixed_of(32768, Over::wrap) == kFixedMin);
  CHECK(fixed_of(-32768, Over::hold) == kFixedMin);
  CHECK(fixed_of(kMin, Over::hold) == kFixedMin);
  CHECK(fixed_of(kMax, Over::wrap).raw == -65536);
  CHECK(floor_of(Fixed{-1}) == -1);
  CHECK(floor_of(Fixed{65535}) == 0);
  CHECK(floor_of(kFixedMin) == -32768);
  CHECK(fixed_near(0.5 / 65536, Over::hold).raw == 1);  // halves go up
  CHECK(fixed_near(-0.5 / 65536, Over::hold).raw == 0);
  CHECK(fixed_near(32768.0, Over::hold) == kFixedMax);
  CHECK(fixed_near(32768.0, Over::wrap) == kFixedMin);
  CHECK(fixed_near(-40000.0, Over::hold) == kFixedMin);
  CHECK(fixed_near(kInf, Over::hold) == kFixedMax);
  CHECK(fixed_near(-kInf, Over::hold) == kFixedMin);
  CHECK(fixed_near(kInf, Over::wrap).raw == 0);
  CHECK(fixed_near(kNan, Over::hold).raw == 0);
  CHECK(fixed_near(kNan, Over::wrap).raw == 0);
  for (const uint32_t w : words()) {
    const Fixed a{static_cast<int32_t>(w)};
    CHECK(fixed_near(to_double(a), Over::wrap) == a);
  }
}

TEST(fixed_text_loses_nothing) {
  CHECK(to_string(Fixed{}) == "0");
  CHECK(to_string(Fixed{1}) == "0.0000152587890625");
  CHECK(to_string(Fixed{-0x8000}) == "-0.5");
  CHECK(to_string(fixed_of(100, Over::hold)) == "100");
  CHECK(to_string(kFixedMax) == "32767.9999847412109375");
  CHECK(to_string(kFixedMin) == "-32768");
  for (const uint32_t w : words()) {
    const Fixed a{static_cast<int32_t>(w)};
    Fixed back{77};
    CHECK(read_fixed(to_string(a), back));
    CHECK(back == a);
  }
  for (int32_t raw = -65536; raw <= 65536; raw += 7) {  // every fraction's digits
    Fixed back{77};
    CHECK(read_fixed(to_string(Fixed{raw}), back) && back.raw == raw);
  }
  Fixed f{77};
  CHECK(read_fixed(".5", f) && f.raw == 0x8000);
  CHECK(read_fixed("-2.", f) && f.raw == -0x20000);
  CHECK(read_fixed("0.00001", f) && f.raw == 1);  // 0.66 of a step
  CHECK(read_fixed("0.99999999999999999999", f) && f == kFixedOne);
  f = Fixed{77};
  for (const char* bad : {"", "-", ".", "-.", "+1", " 1", "1 ", "1e3", "1.2.3", "--1", "nan",
                          "32768", "-32768.1", "32767.99999999", "99999999999999999999999"}) {
    CHECK_MSG(!read_fixed(bad, f), bad);
  }
  CHECK(f.raw == 77);
}

TEST(turns_wrap_and_take_the_short_way) {
  CHECK(Turn{0xffffffffu} + Turn{2} == Turn{1});
  CHECK(Turn{} - Turn{1} == Turn{0xffffffffu});
  CHECK(-kQuarterTurn == Turn{0xc0000000u});
  CHECK(-kHalfTurn == kHalfTurn);
  Turn t = kHalfTurn;
  t += kHalfTurn;
  CHECK(t == Turn{});
  t -= kQuarterTurn;
  CHECK(t == Turn{0xc0000000u});
  CHECK(turn_from(Turn{5}, Turn{5}) == 0);
  CHECK(turn_from(Turn{0xfffffff0u}, Turn{0x10}) == 32);
  CHECK(turn_from(Turn{0x10}, Turn{0xfffffff0u}) == -32);
  CHECK(turn_from(Turn{}, kHalfTurn) == int64_t{1} << 31);  // a half turn is positive both ways
  CHECK(turn_from(kHalfTurn, Turn{}) == int64_t{1} << 31);
  CHECK(turn_from(Turn{}, Turn{0x80000001u}) == -((int64_t{1} << 31) - 1));
}

TEST(turns_to_and_from_degrees_and_radians) {
  CHECK(turn_of_degrees(90) == kQuarterTurn);
  CHECK(turn_of_degrees(-90) == Turn{0xc0000000u});
  CHECK(turn_of_degrees(360) == Turn{});
  CHECK(turn_of_degrees(-720 - 180) == kHalfTurn);
  CHECK(turn_of_degrees(360 - 1e-9) == Turn{});  // the nearest turn is the full one
  CHECK(turn_of_radians(kPi) == kHalfTurn);
  CHECK(turn_of_radians(-kPi / 2) == Turn{0xc0000000u});
  CHECK(degrees_of(kQuarterTurn) == 90.0);
  CHECK(radians_of(kHalfTurn) == kPi);
  CHECK(degrees_of(Turn{0xffffffffu}) < 360.0);
  CHECK(radians_of(Turn{0xffffffffu}) < kTau);
  for (const double bad : {kNan, kInf, -kInf}) {
    CHECK(turn_of_degrees(bad) == Turn{});
    CHECK(turn_of_radians(bad) == Turn{});
  }
  for (const uint32_t w : words()) {
    CHECK(turn_of_degrees(degrees_of(Turn{w})) == Turn{w});
    CHECK(turn_of_radians(radians_of(Turn{w})) == Turn{w});
  }
}
