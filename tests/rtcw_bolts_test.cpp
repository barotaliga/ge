// Lightning (shooters_edge/games/rtcw/client/rtcw_bolts.cpp): whom a tesla gun's bolts strike,
// where the others end, and that a bolt keeps its shape while it stays.
//
// ge:summary Lightning: foes struck, walls found, a loper's strike, a coil's bolts that creep
// ge:keywords rtcw rtcw_bolts lightning tesla loper coil foe wall shocked test
// ge:skill testing
#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_bolts.hpp"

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
  bool classic = true;
  void step(const cl::RtcwBoltSource& s, std::vector<cl::RtcwBoltTarget> foes, int32_t now,
            const cl::RtcwBoltSweep& sweep) {
    cl::step_rtcw_bolts(bolts, {&s, 1}, foes, eye, now, classic, dice, sweep);
  }
  const ge::particles::BoltMark& mark(int32_t entity, size_t n) const {
    return bolts.held.at(entity).seeker.marks[n];
  }
  V3 at(int32_t entity, size_t n) const {  // the engine's up is y
    const auto& a = mark(entity, n).at;
    return {static_cast<float>(a[0]), static_cast<float>(a[2]), static_cast<float>(a[1])};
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
  for (size_t n = 0; n < 4; ++n) first.push_back(run.at(1, n));
  CHECK(run.bolts.scorches.size() == 4);
  for (const auto& s : run.bolts.scorches) CHECK(s.way[0] < -0.5f);
  for (const V3& at : first) CHECK_MSG(std::fabs(at[0] - 200) < 0.1f, std::to_string(at[0]));
  run.step(gun, {}, 2000, wall);
  // But for those too far off its aim, which look again.
  size_t held = 0;
  for (size_t n = 0; n < 4; ++n) {
    const float far = std::hypot(first[n][0], first[n][1], first[n][2]);
    if (first[n][0] < 0.7f * far) continue;
    ++held;
    CHECK(off(run.at(1, n), first[n]) == 0);
  }
  CHECK(held > 0 && run.bolts.scorches.size() == 4 - held);
  run.step(gun, {}, 6000, wall);
  CHECK(off(run.at(1, 0), first[0]) > 0);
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
  V3 ends[4];
  uint32_t serials[4];
  for (size_t n = 0; n < 4; ++n) ends[n] = run.at(7, n), serials[n] = run.mark(7, n).serial;
  int32_t stay = 0;
  run.step(coil, {}, 1010, wall);
  for (size_t n = 0; n < 4; ++n) {
    if (run.mark(7, n).serial != serials[n]) continue;
    ++stay;
    const V3 now = run.at(7, n);
    CHECK(std::fabs(now[0] - ends[n][0]) < 1e-3f);  // along the wall only
    CHECK(now[1] != ends[n][1] || now[2] != ends[n][2]);
  }
  CHECK(stay > 0);
}

TEST(rtcw_a_bolt_stands_while_it_stays_and_writhes_in_the_modern_picture) {
  for (const bool classic : {true, false}) {
    Run run;
    run.classic = classic;
    run.step({.entity = 1}, {}, 1000, wall);
    const auto bend = [&run] {
      const auto& j = run.bolts.ribbons.front().joints[2];
      return V3{j.at[0], j.at[1], j.at[2]};
    };
    const V3 was = bend();
    run.step({.entity = 1}, {}, 1240, wall);  // the same rows, by the clock
    CHECK((off(bend(), was) == 0) == classic);
  }
}

TEST(rtcw_a_charged_loper_lights_the_ground_and_crackles_till_a_moment_after) {
  Run run;
  cl::RtcwBoltSource loper{.kind = cl::RtcwBoltKind::kLoper, .entity = 9, .charged = true};
  const auto crackles = [](const cl::RtcwEffectSound& s) { return off(s.at, {0, 0, -20}) <= 256; };
  run.step(loper, {}, 1000, open);
  CHECK(run.bolts.lights.size() == 2 && run.bolts.heard.size() == 1);
  CHECK(std::ranges::all_of(run.bolts.heard, crackles));
  const auto charge = [&run] { return run.bolts.lights.back(); };
  CHECK(std::ranges::all_of(run.bolts.lights, [](const auto& l) { return l.times == 2; }));
  CHECK(charge().reach >= 450 && charge().reach <= 750 && charge().colour[2] == 1);
  run.step(loper, {}, 1020, open);
  CHECK(run.bolts.heard.empty());  // not so soon again
  loper.charged = false;
  run.step(loper, {}, 1220, open);
  CHECK(run.bolts.heard.size() == 1);
  CHECK(std::fabs(charge().colour[2] - 0.5f) < 1e-4f);
  run.step(loper, {}, 1500, open);
  CHECK(run.bolts.lights.size() == 1 && run.bolts.heard.empty());
}

TEST(rtcw_a_lopers_bolts_snap_where_they_strike_and_fainter_on_walls) {
  Run run;
  cl::RtcwBoltSource loper{.kind = cl::RtcwBoltKind::kLoper, .entity = 9, .strikes = true};
  const V3 me{60, 0, 0};
  std::vector<cl::RtcwBoltTarget> viewer{{.at = me, .viewer = true}};
  run.step(loper, viewer, 1000, open);
  CHECK(run.bolts.heard.size() == 1);  // one for all three
  CHECK(!run.bolts.heard.empty() && off(run.bolts.heard[0].at, me) <= 32);
  viewer[0].dead = true;
  run.step(loper, viewer, 1200, open);
  CHECK(run.bolts.heard.empty() && run.bolts.ribbons.empty());
  loper.strikes = false;
  loper.at = loper.body = {190, 0, 0};
  run.step(loper, {}, 2000, wall);
  CHECK(run.bolts.heard.size() == 1);
  // Thrice as far as the wall is from the eye.
  CHECK(!run.bolts.heard.empty() && std::fabs(run.bolts.heard[0].at[0] - 600) < 0.1f);
}

TEST(rtcw_one_lightning_struck_is_lit_while_it_shines_alive_or_dead) {
  Run run;
  const cl::RtcwBoltSource gun{.entity = 1, .team = 2};
  const V3 ahead{300, 0, 0};
  const auto lit = [&run, &ahead] {
    return std::ranges::any_of(run.bolts.lights, [&ahead](const cl::RtcwTrailLight& l) {
      return l.at[0] == ahead[0] && l.reach <= 256;
    });
  };
  std::vector<cl::RtcwBoltTarget> foe{{.entity = 2, .team = 1, .at = ahead}};
  run.step(gun, foe, 1000, wall);
  CHECK(!lit());  // behind the wall
  run.step(gun, foe, 1300, open);
  CHECK(lit());
  foe[0].dead = true;
  run.step(gun, foe, 1600, open);
  CHECK(lit());
  run.step(gun, foe, 1700, open);
  CHECK(!lit());
}
