// The shadows a game's own things throw in the living light (kits/brush/app/living_shades.hpp):
// which of their triangles are sent, once each, and which body is drawn for which lamp.
//
// ge:summary Tests for living shades: only the bodies a lamp sees are sent, each once, every pair
// ge:keywords living-shades plan_living_shades relight-pair figure-shadow caster-triangles
// ge:skill brush render testing
#include "brush/app/living_shades.hpp"

#include <vector>

#include "check.hpp"

namespace ba = ge::brush::app;
namespace gr = ge::render;

namespace {

gr::RelightPair pair_of(uint32_t figure) {
  gr::RelightPair p{};
  p.figure = figure;
  return p;
}

// `n` corners, each its number in x.
std::vector<float> corners(uint32_t n) {
  std::vector<float> at;
  for (uint32_t i = 0; i < n; ++i) at.insert(at.end(), {float(i), 0, 0});
  return at;
}

}  // namespace

TEST(only_what_a_lamp_sees_is_sent_and_once) {
  // Figure 4 stands before two lamps, 6 before one, 5 before none; figure 9 is a model's.
  const std::vector<gr::RelightPair> pairs{pair_of(6), pair_of(4), pair_of(9), pair_of(4)};
  const std::vector<ba::ShadeBody> bodies{{4, 0, 3}, {5, 3, 6}, {6, 9, 3}};
  std::vector<ba::ShadeRun> runs;
  std::vector<float> kept;
  ba::plan_living_shades(pairs, bodies, corners(12), runs, kept);
  CHECK(runs.size() == 3);
  CHECK(kept.size() == size_t{6} * 3);  // the two bodies' corners, 4's sent once for both its lamps
  CHECK(runs[0].pair == 0 && runs[0].count == 3 && kept[size_t{runs[0].first} * 3] == 9);
  CHECK(runs[1].pair == 1 && runs[1].count == 3 && kept[size_t{runs[1].first} * 3] == 0);
  CHECK(runs[2].pair == 3 && runs[2].first == runs[1].first);
}

TEST(what_is_no_figure_or_has_no_triangles_throws_none) {
  const std::vector<gr::RelightPair> pairs{pair_of(0), pair_of(1), pair_of(2)};
  // Past the most a frame lights; empty; and corners that are not there.
  const std::vector<ba::ShadeBody> bodies{{-1, 0, 3}, {1, 0, 0}, {2, 3, 6}};
  std::vector<ba::ShadeRun> runs{{0, 0, 3}};
  std::vector<float> kept{1, 2, 3};
  ba::plan_living_shades(pairs, bodies, corners(6), runs, kept);
  CHECK(runs.empty());
  CHECK(kept.empty());
}
