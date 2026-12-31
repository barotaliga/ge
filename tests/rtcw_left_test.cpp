// The specks another game's shots leave, flown between two frames of Wolfenstein's classic picture.
//
// ge:summary Tests of the specks of a borrowed weapon's shots: shown, fallen, faded and gone
// ge:keywords rtcw classic-remix specks particles worn-fx test
// ge:skill testing render
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_left.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::render;

namespace {

gr::Particle speck(float up_a_second) {
  gr::Particle p{};
  p.p[0] = 1, p.p[1] = 2, p.p[2] = 3;
  p.v[1] = up_a_second;
  p.life = 1;
  p.opacity = 1;
  p.tint[0] = p.tint[1] = p.tint[2] = 1;
  return p;
}

}  // namespace

TEST(a_speck_is_shown_where_it_was_thrown_then_flies_and_fades) {
  cl::RtcwLeftSpecks specks;
  const std::vector<gr::Particle> thrown = {speck(10)};
  specks.step(thrown, 1000);
  CHECK(specks.shown().size() == 1);
  if (specks.shown().size() != 1) return;
  const float from = specks.shown()[0].at[1];
  const uint8_t strong = specks.shown()[0].rgba[3];
  CHECK(from == 2 && strong > 200);
  specks.step({}, 1050);
  specks.step({}, 1100);
  CHECK(specks.shown().size() == 1);
  if (specks.shown().size() != 1) return;
  CHECK(specks.shown()[0].at[1] > from + 0.4f);
  CHECK(specks.shown()[0].at[0] == 1);
  CHECK(specks.shown()[0].rgba[3] < strong);
}

TEST(a_speck_is_gone_at_its_life_s_end) {
  cl::RtcwLeftSpecks specks;
  const std::vector<gr::Particle> thrown = {speck(0)};
  specks.step(thrown, 1000);
  for (int32_t ms = 1050; ms <= 2200; ms += 50) specks.step({}, ms);
  CHECK(specks.shown().empty());
}

TEST(a_clock_gone_back_clears_the_air) {
  cl::RtcwLeftSpecks specks;
  const std::vector<gr::Particle> thrown = {speck(0), speck(1)};
  specks.step(thrown, 5000);
  CHECK(specks.shown().size() == 2);
  specks.step({}, 100);
  CHECK(specks.shown().empty());
}
