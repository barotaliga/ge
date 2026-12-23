// engine/ragdoll's crowds: a new corpse always gets a place, taken from the one least missed; steps
// are shared within the budget, coarser far off, and no body in sight is ever left standing in the
// air; a body stepped coarsely still comes down and lies on the floor.
//
// ge:summary Test: a full house still has room for a death, steps shared in a budget, coarse falls
// ge:keywords test ragdoll corpse crowd budget evict substeps
// ge:skill assets testing
#include <algorithm>
#include <array>
#include <numeric>
#include <vector>

#include "check.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/crowd.hpp"
#include "ragdoll_support.hpp"

namespace {

namespace gr = ge::ragdoll;

gr::Lying lying(bool seen, bool resting, double age, double away) {
  return {true, seen, resting, age, away};
}

}  // namespace

TEST(a_new_corpse_always_has_a_place) {
  CHECK(gr::room_for({}) == -1);
  std::vector<gr::Lying> all{lying(true, true, 9, 3), lying(true, false, 1, 3), {},
                             lying(false, true, 2, 3)};
  CHECK(gr::room_for(all) == 2);  // the free one
  all[2] = lying(true, true, 30, 3);
  CHECK(gr::room_for(all) == 3);  // out of sight, though newer
  all[3].seen = true;
  CHECK(gr::room_for(all) == 2);  // then the oldest at rest
  all[2].age = 9;
  all[0].away = 60;
  CHECK(gr::room_for(all) == 0);  // of two as old, the far one
  for (gr::Lying& l : all) l = lying(true, false, 0, 0);
  CHECK(gr::room_for(all) >= 0);  // all falling before the eye: still one
}

TEST(steps_are_shared_in_the_budget) {
  std::vector<gr::Lying> all{lying(true, false, 0, 2), lying(true, false, 0, 20),
                             lying(true, false, 0, 80), lying(false, false, 0, 2),
                             lying(true, true, 9, 2), {}};
  std::vector<int32_t> small(all.size());
  gr::share_steps(all, 100, small);
  CHECK(small[0] == gr::kFineSteps && small[1] == gr::kFineSteps / 2);
  CHECK(small[2] == gr::kCoarseSteps && small[3] == gr::kCoarseSteps);
  CHECK(small[4] == 0 && small[5] == 0);

  // Forty more: inside the budget, the near and new still finer than the rest.
  for (int32_t i = 0; i < 40; ++i) all.push_back(lying(i % 2 == 0, false, 0.1 * i, 5 + i));
  small.resize(all.size());
  gr::share_steps(all, 80, small);
  CHECK(std::accumulate(small.begin(), small.end(), 0) <= 80);
  CHECK(small[0] == *std::max_element(small.begin(), small.end()));
  for (size_t i = 0; i < all.size(); ++i)
    if (all[i].seen && all[i].used && !all[i].resting) CHECK(small[i] >= gr::kCoarseSteps);

  // A budget too small for those in sight is overrun rather than one of them left in the air.
  gr::share_steps(all, 1, small);
  for (size_t i = 0; i < all.size(); ++i)
    CHECK((small[i] > 0) == (all[i].seen && all[i].used && !all[i].resting));
}

TEST(a_coarse_fall_still_ends_on_the_floor) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  gr::Corpse c = ge::test::dead(ge::test::dummy(), 4, 3);
  gr::Blow b;
  b.at = {4, 41, 1};
  b.push = {-70, 5, 0};
  gr::strike(c, b);
  gr::CorpseSettings set;
  set.substeps = gr::kCoarseSteps;
  for (int32_t i = 0; i < 8 * 120; ++i) gr::step_corpse(c, world, set, 1.0 / 120);
  CHECK(gr::resting(c));
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i)
    CHECK(c.part[i].at.p.y > 0 && c.part[i].at.p.y < 0.35 * c.height);
}
