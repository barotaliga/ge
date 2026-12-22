// engine/render/blackbody.hpp: a blackbody's colour reddens as it cools, its luminance climbs by
// decades with its heat (a perfect radiator at platinum's freezing point is about 6e5 cd/m^2), and
// the shaders' table rises row by row to 1 at its last.
//
// ge:summary Tests for the blackbody: colour by heat, absolute luminance, the table
// ge:keywords test render blackbody planck kelvin luminance table
// ge:skill render testing
#include <algorithm>
#include <cmath>

#include "check.hpp"
#include "render/blackbody.hpp"

namespace {
namespace r = ge::render;
}  // namespace

TEST(the_blackbody_reddens_as_it_cools) {
  const r::Blackbody hot = r::blackbody(3000), warm = r::blackbody(1500);
  CHECK(hot.rgb[2] > warm.rgb[2] && hot.rgb[1] > warm.rgb[1]);
  CHECK(r::blackbody(1000).luminance == 1.0);
  CHECK(hot.luminance > warm.luminance * 100);
  // A perfect radiator at 2042 K (platinum's freezing point) is about 6e5 cd/m^2.
  const double pt = r::blackbody_cd(2042);
  CHECK(pt > 5e5 && pt < 7e5);
  float table[r::kBlackbodyRows][4];
  r::blackbody_table(table);
  CHECK(table[r::kBlackbodyRows - 1][3] == 1.0f);
  for (uint32_t i = 1; i < r::kBlackbodyRows; ++i) CHECK(table[i][3] > table[i - 1][3]);
}

// The last few temperatures are kept: whatever was asked in between, a temperature gives its bits.
TEST(a_temperature_gives_the_same_bits_whatever_was_asked_before) {
  const r::Blackbody first = r::blackbody(1900);
  const double cd = r::blackbody_cd(1900);
  for (int pass = 0; pass < 2; ++pass) {
    for (int i = 0; i < 20; ++i) CHECK(r::blackbody_cd(1901 + i) > r::blackbody_cd(1900 + i));
    const r::Blackbody again = r::blackbody(1900);
    for (int c = 0; c < 3; ++c) CHECK_BITS(again.rgb[c], first.rgb[c]);
    CHECK_BITS(again.luminance, first.luminance);
    CHECK_BITS(r::blackbody_cd(1900), cd);
  }
}

TEST(a_cooling_light_reads_the_blackbody_to_two_thousandths) {
  for (int i = 0; i < 1738; ++i) {  // 590 K to 7017 K
    const double k = 590 + 3.7 * i;
    const r::HeatLight got = r::heat_light(k);
    const r::Blackbody want = r::blackbody(k);
    for (int c = 0; c < 3; ++c)
      CHECK(std::abs(got.rgb[c] - want.rgb[c]) < 2e-3 * std::max(want.rgb[c], 1.0f));
    CHECK(std::abs(got.cd / r::blackbody_cd(k) - 1) < 2e-3);
  }
  // A colder core than any glow keeps its light above nothing and never a NaN.
  CHECK(r::heat_light(200).cd >= 0 && r::heat_light(600).cd > 0);
}
