// Return to Castle Wolfenstein's character straight run: when it is tried, the way, the trial on a
// flat floor (reaching the goal it touches, passing a marker, stopped by another entity) and when a
// trial is taken.
//
// ge:summary Tests of Return to Castle Wolfenstein's character straight run
// ge:keywords rtcw cast straight-run predict-movement test
// ge:skill shooter
#include <cstdint>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_run.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
using ge::shooter::Vec3f;

// A floor at height 0 and one wall across x at `wall_x`, answered as entity `wall`.
struct Field {
  float wall_x = 1e9f;
  int32_t wall = gc::kRtcwEntityWorld;
  int32_t stops_from = 0;  // entities below this stop the trial

  static gc::RtcwTrace trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t,
                             int32_t) {
    const auto& f = *static_cast<const Field*>(ctx);
    gc::RtcwTrace t;
    const Vec3f run = end - start;
    if (start.z + mins.z + run.z < 0 && run.z < 0) {
      t.fraction = (start.z + mins.z) / -run.z;
      t.normal = {0, 0, 1};
      t.entity = gc::kRtcwEntityWorld;
    }
    const float front = f.wall_x - maxs.x;
    if (run.x > 0 && start.x <= front && start.x + run.x > front) {
      const float at = (front - start.x) / run.x;
      if (at < t.fraction) {
        t.fraction = at;
        t.normal = {-1, 0, 0};
        t.entity = f.wall;
      }
    }
    t.fraction = t.fraction < 0 ? 0 : t.fraction;
    t.end = start + run * t.fraction;
    return t;
  }
  static int32_t contents(void*, Vec3f, int32_t) { return 0; }
  static bool stops(void* ctx, int32_t entity) {
    return entity < static_cast<const Field*>(ctx)->stops_from;
  }
  // Full speed forward, facing along the way.
  static gc::RtcwCommand command(void*, Vec3f dir, float) {
    gc::RtcwCommand cmd;
    cmd.angles[1] = dir.y < 0 ? -gc::rtcw_angle_to_short(90) : 0;
    cmd.forward_move = 127;
    return cmd;
  }
};

sv::RtcwRunHost host_of(Field& f) {
  return {&f, {&f, Field::trace, Field::contents}, Field::stops, Field::command};
}

}  // namespace

TEST(rtcw_cast_run_is_tried_on_the_ground_by_slow_runners_or_on_a_clear_line) {
  struct Step {
    float running;
    bool ground, clear, tries;
  };
  const Step steps[] = {
      {200, true, true, true},
      {200, true, false, false},
      {100, true, false, true},
      {100, false, true, false},
  };
  for (const Step& st : steps)
    CHECK(sv::rtcw_cast_run_tries(st.ground, st.running, st.clear) == st.tries);
  Vec3f dir;
  CHECK(sv::rtcw_cast_run_way({0, 0, 0}, {30, 0, 40}, false, dir) == 30.0f);
  CHECK(dir.x == 1.0f && dir.z == 0.0f);
  CHECK(sv::rtcw_cast_run_way({0, 0, 0}, {30, 0, 40}, true, dir) == 50.0f);
}

TEST(rtcw_cast_run_trial_reaches_passes_or_is_stopped) {
  const gc::RtcwPlayerState ps = gc::rtcw_spawn_state({0, 0, 24});
  // The goal is the wall itself: touched, reached.
  Field to_wall;
  to_wall.wall_x = 300;
  to_wall.wall = 100;
  sv::RtcwRunGoal goal{100, {300, 0, 24}, false};
  const sv::RtcwRunTrial reached = sv::rtcw_cast_run_trial(ps, goal, false, host_of(to_wall));
  CHECK(reached.stop == sv::RtcwRunStop::kReached);
  CHECK(sv::rtcw_cast_run_taken(reached, 300, 320, 0.8f));
  // A marker in the open: reached on passing it.
  Field open;
  goal = {200, {250, 0, 24}, true};
  const sv::RtcwRunTrial passed = sv::rtcw_cast_run_trial(ps, goal, false, host_of(open));
  CHECK(passed.stop == sv::RtcwRunStop::kReached);
  CHECK_MSG(passed.end.x > 250.0f, std::to_string(passed.end.x));
  // A client in the way of a marker behind it: stopped.
  Field blocked;
  blocked.wall_x = 150;
  blocked.wall = 5;
  blocked.stops_from = 64;
  const sv::RtcwRunTrial stopped = sv::rtcw_cast_run_trial(ps, goal, false, host_of(blocked));
  CHECK(stopped.stop == sv::RtcwRunStop::kStopped);
  CHECK(!sv::rtcw_cast_run_taken(stopped, 250, 320, 0.8f));
  // A wall that is not the goal and does not stop it: it slides on and never gets there.
  blocked.stops_from = 0;
  const sv::RtcwRunTrial stuck = sv::rtcw_cast_run_trial(ps, goal, false, host_of(blocked));
  CHECK(stuck.stop == sv::RtcwRunStop::kNone && stuck.runs == 10);
}

TEST(rtcw_cast_run_a_slow_trial_is_not_taken) {
  struct Step {
    int32_t runs;
    float distance;
    bool taken;
  };
  // Running at 256 (320 x 0.8): a second plus the distance's time.
  const Step steps[] = {{0, 0, true}, {1, 0, true}, {2, 0, false}, {2, 256, true}, {3, 256, false}};
  for (const Step& st : steps) {
    sv::RtcwRunTrial t;
    t.stop = sv::RtcwRunStop::kReached;
    t.runs = st.runs;
    CHECK(sv::rtcw_cast_run_taken(t, st.distance, 320, 0.8f) == st.taken);
  }
}
