// Return to Castle Wolfenstein's character straight run (rtcw_cast_run.hpp).
//
// ge:summary Return to Castle Wolfenstein's character straight run: a trial of the player move
// ge:keywords rtcw cast straight-run predict-movement
// ge:skill shooter
// ge:test tests/rtcw_cast_run_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_run.hpp"

#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
namespace gc = ge::classic;

// The trial: how many runs, how long each, and how near a marker's pass counts.
struct Trial {
  int32_t runs;
  int32_t run_ms;
  float marker_pass;
};
constexpr Trial kTrial{10, 800, 8};

// The slack a taken run may lose: a second.
constexpr float kSlackS = 1;

int32_t no_dice(void*) { return 0; }

// Whether the run from `last` to `now` passed the marker at `at`, which lay along `start` from
// where the trial began.
bool passed_marker(sh::Vec3f at, sh::Vec3f start, sh::Vec3f last, sh::Vec3f now) {
  if (sh::dot(start, at - now) >= 0) return false;
  const sh::Vec3f run = now - last;
  const float run2 = sh::dot(run, run);
  sh::Vec3f nearest = last;
  if (run2 > 0) nearest = last + run * (sh::dot(at - last, run) / run2);
  return sh::length(at - nearest) < kTrial.marker_pass;
}

}  // namespace

bool rtcw_cast_run_tries(bool on_ground, float running_speed, bool clear) {
  return on_ground && (running_speed < kRtcwRunSlowRunner || clear);
}

float rtcw_cast_run_way(sh::Vec3f from, sh::Vec3f to, bool swimming, sh::Vec3f& dir) {
  dir = to - from;
  if (!swimming) dir.z = 0;
  return sh::normalize(dir);
}

RtcwRunTrial rtcw_cast_run_trial(gc::RtcwPlayerState ps, const RtcwRunGoal& goal, bool swimming,
                                 const RtcwRunHost& host) {
  RtcwRunTrial out;
  const sh::Vec3f start_way = goal.at - sh::Vec3f{ps.origin[0], ps.origin[1], ps.origin[2]};
  gc::RtcwMoveKeep keep;
  const gc::RtcwMoveRules rules = gc::rtcw_move_rules(gc::RtcwRelease::kSingle);
  sh::Vec3f dir;
  rtcw_cast_run_way({ps.origin[0], ps.origin[1], ps.origin[2]}, goal.at, swimming, dir);
  gc::RtcwCommand cmd = host.command(host.ctx, dir, kRtcwRunSpeed);
  for (out.runs = 0; out.runs < kTrial.runs; ++out.runs) {
    const sh::Vec3f last{ps.origin[0], ps.origin[1], ps.origin[2]};
    gc::RtcwMove m;
    m.cmd = cmd;
    m.cmd.server_time = kTrial.run_ms;
    m.old_cmd = m.cmd;
    m.no_footsteps = true;
    m.dice = {nullptr, no_dice};
    ps.command_time = 0;
    gc::rtcw_move(ps, keep, m, host.world, rules);
    const sh::Vec3f now{ps.origin[0], ps.origin[1], ps.origin[2]};
    out.end = now;
    if (goal.marker && passed_marker(goal.at, start_way, last, now)) {
      out.stop = RtcwRunStop::kReached;
      return out;
    }
    for (int i = 0; i < m.touch_count; ++i) {
      const int32_t e = m.touch[i];
      if (e == ps.ground_entity || e == gc::kRtcwEntityWorld) continue;
      if (e == goal.entity) {
        out.stop = RtcwRunStop::kReached;
        return out;
      }
      if (host.stops(host.ctx, e)) {
        out.stop = RtcwRunStop::kStopped;
        return out;
      }
    }
    rtcw_cast_run_way(now, goal.at, swimming, dir);
    const int32_t time = cmd.server_time;
    cmd = host.command(host.ctx, dir, kRtcwRunSpeed);
    cmd.server_time = time;
  }
  return out;
}

bool rtcw_cast_run_taken(const RtcwRunTrial& trial, float distance, float speed, float run_scale) {
  if (trial.stop != RtcwRunStop::kReached) return false;
  const float spent = static_cast<float>(trial.runs * kTrial.run_ms) / 1000;
  return spent < kSlackS + distance / (speed * run_scale);
}

}  // namespace shooters_edge::server
