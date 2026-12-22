// Lightning (shooters_edge/rtcw/client/rtcw_bolts.cpp): whom a tesla gun's bolts strike, where the
// others end, and that a bolt keeps its shape while it stays.
//
// ge:summary Lightning: foes struck, walls found, a loper's strike, a coil's bolts that creep
// ge:keywords rtcw rtcw_bolts lightning tesla loper coil foe wall shocked test
// ge:skill testing
#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/rtcw/client/rtcw_bolts.hpp"

namespace {

namespace cl = shooters_edge::client;
using V3 = std::array<float, 3>;

// A wall across x at 200, wide open otherwise.
cl::RtcwBoltMet wall(const V3& from, const V3& to) {
  constexpr float kWall = 200;
  if (to[0] <= kWall || from[0] > kWall) return {};
  return {.part = (kWall - from[0]) / (to[0] - from[0]), .normal = {-1, 0, 0}};
}
cl::RtcwBoltMet open(const V3&, const V3&) { return {}; }

struct Run {
  cl::RtcwBolts bolts;
  ge::core::Rng dice = ge::core::make_rng(5);
  cl::RtcwGlowEye eye;
  void step(const cl::RtcwBoltSource& s, std::vector<cl::RtcwBoltTarget> foes, int32_t now,
            const cl::RtcwBoltSweep& sweep) {
    cl::step_rtcw_bolts(bolts, {&s, 1}, foes, eye, now, dice, sweep);
  }
  V3 end(size_t n) const {
    const auto& j = bolts.ribbons[n].joints.back();
    return {j.at[0], j.at[1], j.at[2]};
  }
};

float off(const V3& a, const V3& b) {
  return std::max({std::fabs(a[0] - b[0]), std::fabs(a[1] - b[1]), std::fabs(a[2] - b[2])});
}

}  // namespace

TEST(rtcw_a_tesla_strikes_the_foes_ahead_and_no_friend) {
  Run run;
  const cl::RtcwBoltSource gun{.entity = 1, .team = 2};
  const V3 ahead{300, 0, 0};
  run.step(gun,
           {{.entity = 2, .team = 1, .at = ahead},
            {.entity = 3, .team = 2, .at = {200, 0, 0}},
            {.entity = 4, .team = 1, .at = {-300, 0, 0}},
            {.entity = 5, .team = 1, .at = {900, 0, 0}}},
           1000, open);
  CHECK(!run.bolts.ribbons.empty());
  for (size_t n = 0; n < run.bolts.ribbons.size(); ++n) CHECK(off(run.end(n), ahead) <= 28);
  CHECK(cl::rtcw_shocked(run.bolts, 2, 1000) == 1);
  CHECK(std::fabs(cl::rtcw_shocked(run.bolts, 2, 1200) - 0.5f) < 1e-4f);
  for (const int32_t other : {3, 4, 5}) CHECK(cl::rtcw_shocked(run.bolts, other, 1000) == 0);
}

TEST(rtcw_a_tesla_with_no_foe_stays_on_the_walls_it_finds) {
  Run run;
  const cl::RtcwBoltSource gun{.entity = 1};
  run.step(gun, {}, 1000, wall);
  std::vector<V3> first;
  for (const auto& e : run.bolts.held.at(1).ends) first.push_back(e.at);
  CHECK(first.size() == 4 && run.bolts.scorches.size() == 4);
  for (const auto& s : run.bolts.scorches) CHECK(s.way[0] < -0.5f);
  for (const V3& at : first) CHECK_MSG(std::fabs(at[0] - 200) < 0.1f, std::to_string(at[0]));
  run.step(gun, {}, 2000, wall);
  CHECK(run.bolts.scorches.empty());
  for (size_t n = 0; n < 4; ++n) CHECK(off(run.bolts.held.at(1).ends[n].at, first[n]) == 0);
  run.step(gun, {}, 6000, wall);
  CHECK(off(run.bolts.held.at(1).ends[0].at, first[0]) > 0);
  CHECK(run.bolts.lights.size() == 1);
}

TEST(rtcw_a_bolt_that_struck_nobody_dies_away) {
  Run run;
  run.eye.at[0] = 100, run.eye.at[2] = 400;  // as far from either end
  run.step({.entity = 1}, {}, 1000, wall);
  const auto& bolt = run.bolts.ribbons.back().joints;
  CHECK(bolt.front().strength == 1 && bolt.back().strength == 0);
  CHECK(bolt.front().wide > bolt.back().wide);
}

TEST(rtcw_a_loper_strikes_the_viewer_and_else_the_ground_near_it) {
  Run run;
  cl::RtcwBoltSource loper{.kind = cl::RtcwBoltKind::kLoper, .entity = 9, .charged = true};
  const V3 me{100, 40, 0};
  loper.strikes = true;
  run.step(loper, {{.entity = 0, .at = me, .viewer = true}}, 1000, open);
  CHECK(run.bolts.ribbons.size() == 9);
  for (size_t n = 0; n < run.bolts.ribbons.size(); ++n) CHECK(off(run.end(n), me) <= 32);
  loper.strikes = loper.charged = false;
  run.step(loper, {}, 2000, open);
  CHECK(run.bolts.ribbons.empty());  // nothing near to end on
  CHECK(run.bolts.lights.size() == 1);
}

TEST(rtcw_a_coils_bolts_stay_and_creep) {
  Run run;
  const cl::RtcwBoltSource coil{.kind = cl::RtcwBoltKind::kCoil,
                                .entity = 7,
                                .toward = {400, 0, 0},
                                .round = 50,
                                .stays_ms = 5000};
  run.step(coil, {}, 1000, wall);
  const auto ends = run.bolts.held.at(7).ends;
  int32_t stay = 0;
  run.step(coil, {}, 1010, wall);
  for (size_t n = 0; n < ends.size(); ++n) {
    const auto& now = run.bolts.held.at(7).ends[n];
    if (now.since_ms != ends[n].since_ms) continue;
    ++stay;
    CHECK(now.creeps[0] == 0);  // along the wall only
    CHECK(now.creeps[1] != 0 || now.creeps[2] != 0);
  }
  CHECK(stay > 0);
}
