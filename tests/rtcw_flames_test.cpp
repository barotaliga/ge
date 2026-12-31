// The flamethrower's fire (shooters_edge/games/rtcw/client/rtcw_flames.cpp): how far it reaches,
// that it is one stream at any frame rate, slides along a wall, and what is left when the trigger
// goes.
//
// ge:summary Flames: reach, one stream at any frame rate, along a wall, the pilot flame
// ge:keywords rtcw rtcw_flames flamethrower fire stream jet flame pilot-flame test
// ge:skill testing
#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_flames.hpp"

namespace {

namespace cl = shooters_edge::client;
using V3 = std::array<float, 3>;

constexpr int32_t kStart = 5000;

// Nothing in the way up to a wall across x at `wall`.
cl::RtcwFlameSweep room(float wall) {
  return [wall](const V3& from, const V3& to, int32_t) {
    cl::RtcwFlameMet met;
    if (to[0] <= wall || from[0] > wall) return met;
    met.part = std::max(0.0f, (wall - 0.1f - from[0]) / (to[0] - from[0]));
    met.normal = {-1, 0, 0};
    return met;
  };
}

struct Run {
  cl::RtcwFlames flames;
  cl::RtcwGlowEye eye;
  int32_t now = kStart;
  Run() {
    // From the side, looking across the stream.
    eye.at[0] = 300, eye.at[1] = -600;
    eye.axes[0][1] = 1, eye.axes[1][0] = -1, eye.axes[2][2] = 1;
  }
  void on(int32_t for_ms, bool burns, int32_t frame_ms, float wall = 1e6f, V3 way = {1, 0, 0}) {
    for (const int32_t until = now + for_ms; now < until; now += frame_ms) {
      const cl::RtcwNozzle n{.entity = 7, .burns = burns, .way = way, .facing = way};
      cl::step_rtcw_flames(flames, {&n, 1}, eye, now, true, room(wall));
    }
  }
  float farthest() const {
    float far = 0;
    for (const auto& s : flames.fire.jets)
      for (const auto& l : s.flames) far = std::max(far, l.at[0]);
    return far;
  }
};

}  // namespace

TEST(rtcw_fire_reaches_as_far_as_its_range) {
  Run run;
  run.on(3000, true, 10);
  CHECK_MSG(run.farthest() > 600 && run.farthest() < 900, std::to_string(run.farthest()));
  CHECK(run.flames.fire.jets.size() == 1);
  CHECK(run.flames.ribbons.size() == 3);  // the cone and the jet's two blades
  CHECK_MSG(run.flames.shown.size() > 5 && run.flames.shown.size() < 120,
            std::to_string(run.flames.shown.size()));
}

TEST(rtcw_fire_is_the_same_stream_at_any_frame_rate) {
  Run fast, slow;
  fast.on(2000, true, 8);
  slow.on(2000, true, 25);
  CHECK_MSG(std::fabs(fast.farthest() - slow.farthest()) < 80,
            std::to_string(fast.farthest()) + " " + std::to_string(slow.farthest()));
}

TEST(rtcw_fire_stays_before_a_wall_and_keeps_burning_there) {
  Run run;
  run.on(2000, true, 10, 250);
  CHECK_MSG(run.farthest() <= 260, std::to_string(run.farthest()));
  const auto& licks = run.flames.fire.jets.front().flames;
  const auto slow = std::ranges::count_if(licks, [](const auto& l) { return l.speed <= 60; });
  CHECK_MSG(slow > 5, std::to_string(slow) + " of " + std::to_string(licks.size()));
}

TEST(rtcw_a_pilot_flame_is_short_blue_and_gone_once_the_fire_starts) {
  Run run;
  run.on(500, false, 10);
  CHECK(run.farthest() < 150);
  CHECK(run.flames.shown.empty());
  CHECK(run.flames.lights.size() == 1);
  if (!run.flames.lights.empty())
    CHECK(run.flames.lights[0].colour[2] > 0 && run.flames.lights[0].colour[0] == 0);
  run.on(10, true, 10);
  CHECK(run.flames.fire.jets.size() == 1);
  CHECK(run.flames.lights.empty());  // the campaign's stream, in the classic picture
}

TEST(rtcw_a_stream_lights_the_room_farther_the_more_of_it_burns) {
  float reach[2] = {};
  for (const int n : {0, 1}) {
    Run run;
    run.flames.fire.laws = ge::classic::rtcw_fire_laws(ge::classic::RtcwRelease::kMulti);
    run.on(n == 0 ? 50 : 1500, true, 10);
    CHECK(run.flames.lights.size() == 1);
    if (run.flames.lights.empty()) return;
    const cl::RtcwTrailLight& l = run.flames.lights[0];
    CHECK(l.colour[0] > l.colour[1] && l.colour[1] > l.colour[2]);
    CHECK(l.at[0] > 0 && l.at[0] < run.farthest());  // within its fire
    reach[n] = l.reach;
  }
  CHECK_MSG(reach[1] > 2 * reach[0], std::to_string(reach[0]) + " " + std::to_string(reach[1]));
}

TEST(rtcw_fire_burns_out_after_the_trigger_goes) {
  Run run;
  run.on(1000, true, 10);
  const size_t before = run.flames.shown.size();
  cl::step_rtcw_flames(run.flames, {}, run.eye, run.now += 100, true, room(1e6f));
  CHECK(!run.flames.shown.empty() && before > 0);
  cl::step_rtcw_flames(run.flames, {}, run.eye, run.now += 2000, true, room(1e6f));
  CHECK(run.flames.shown.empty() && run.flames.fire.jets.empty());
}

TEST(rtcw_a_jet_goes_out_with_the_trigger_but_fades_in_the_modern_picture) {
  for (const bool classic : {true, false}) {
    Run run;
    run.on(1000, true, 10);
    CHECK(run.flames.ribbons.size() == 3);
    cl::step_rtcw_flames(run.flames, {}, run.eye, run.now += 40, classic, room(1e6f));
    CHECK(run.flames.ribbons.empty() == classic);
  }
}

TEST(rtcw_flames_that_join_are_one_from_then_on) {
  Run run;
  run.on(2000, true, 10);
  const size_t flying = run.flames.fire.jets.front().flames.size();
  CHECK_MSG(flying > 40 && flying < 200, std::to_string(flying));  // some 300 were lit
}

TEST(rtcw_a_matchs_fire_leaves_faster_stops_sooner_and_bounces) {
  Run match, single;
  match.flames.fire.laws = ge::classic::rtcw_fire_laws(ge::classic::RtcwRelease::kMulti);
  match.on(150, true, 10), single.on(150, true, 10);
  CHECK(match.farthest() > single.farthest());
  match.on(1850, true, 10), single.on(1850, true, 10);
  CHECK_MSG(match.farthest() < single.farthest() - 150, std::to_string(match.farthest()));

  Run wall;
  wall.flames.fire.laws = match.flames.fire.laws;
  wall.on(1000, true, 10, 200);
  const auto& licks = wall.flames.fire.jets.front().flames;
  CHECK(std::ranges::any_of(licks, [](const auto& l) { return l.way[0] < -0.9f; }));
}
