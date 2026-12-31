// Return to Castle Wolfenstein's character at rest (rtcw_cast_idle.hpp).
//
// ge:summary Return to Castle Wolfenstein's character at rest: the idle look, the head look, and
// ge:summary going to see a friend
// ge:keywords rtcw cast idle idle-yaw headlook inspect-friendly
// ge:skill shooter
// ge:test tests/rtcw_cast_idle_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_idle.hpp"

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
namespace gc = ge::classic;
namespace core = ge::core;

// The look round's timing (ms): how long past its next look it picks a heading, the hold after a
// near heading (least, spread), after a wide one, and what counts as near (degrees).
struct Pick {
  int32_t stale_ms;
  int32_t near_least_ms, near_spread_ms;
  int32_t wide_ms;
  int32_t near_deg;
};
constexpr Pick kPick{3000, 1000, 2500, 500, 45};
constexpr int kYawTries = 4;
constexpr float kHeadLookTactical = 0.5F;

constexpr float kTurn = ge::gen3::kTurn;

// An angle in 0..360 on the 16-bit grid.
float on_grid(float a) {
  return kTurn / (1 << 16) * static_cast<float>(gc::rtcw_angle_to_short(a));
}
// From `b` round to `a` on the grid, in -180..180.
float round_to(float a, float b) {
  const float d = on_grid(a - b);
  return d > kTurn / 2 ? d - kTurn : d;
}

}  // namespace

float rtcw_cast_random_yaw(core::Rng& rng, float ideal_yaw, const RtcwYawLine& line) {
  float best = 0, best_yaw = 0;
  for (int i = 0; i < kYawTries; ++i) {
    const float yaw = static_cast<float>(core::next(rng)) * kTurn;
    const float got = line.clear(line.ctx, yaw);
    if (got >= 1) return yaw;
    if (best == 0 || best < got) {
      best = got;
      best_yaw = yaw;
    }
  }
  return best != 0 ? best_yaw : ideal_yaw;
}

void rtcw_cast_idle_look(RtcwIdle& idle, sh::Vec3f& ideal, const RtcwIdleLookNow& now,
                         core::Rng& rng, const RtcwYawLine& line) {
  if (now.may_pick && idle.next_look_at < now.now) {
    if (idle.next_look_at + kPick.stale_ms >= now.now) return;
    idle.yaw = rtcw_cast_random_yaw(rng, ideal.y, line);
    const float turn = round_to(idle.yaw, ideal.y);
    const bool near =
        static_cast<int32_t>(turn) > -kPick.near_deg && static_cast<int32_t>(turn) < kPick.near_deg;
    idle.next_look_at =
        now.now + (near ? kPick.near_least_ms + core::int_in(rng, 0, kPick.near_spread_ms - 1)
                        : kPick.wide_ms);
    idle.yaw_left = turn;
    ideal.x = 0;
    return;
  }
  if (idle.yaw_left == 0) return;
  idle.yaw_left = round_to(idle.yaw, ideal.y);
  ideal.y = on_grid(ideal.y + idle.yaw_left * now.think_s);
}

void rtcw_cast_face_halved(sh::Vec3f& ideal, sh::Vec3f origin, sh::Vec3f at) {
  const sh::Vec3f dir = at - origin;
  if (sh::length(dir) < 1) {
    ideal.x = 0;
    return;
  }
  ideal = ge::gen3::to_angles(dir);
  ideal.x = round_to(ideal.x, 0) * 0.5F;
}

bool rtcw_cast_head_looks(bool has_enemy, float tactical, bool no_head_look) {
  return !has_enemy && tactical >= kHeadLookTactical && !no_head_look;
}

bool rtcw_cast_inspect_start(RtcwIdle& idle, int32_t friend_slot, RtcwSeen& seen,
                             const RtcwInspectAsk& ask) {
  seen.marks &= ~kRtcwSeenInspect;
  idle.route_seen = false;
  if (ask.fighting || ask.dead) seen.marks |= kRtcwSeenInspected;
  if (!ask.dead && ask.denied) {
    seen.marks |= kRtcwSeenInspected;
    return false;
  }
  idle.inspect = friend_slot;
  return true;
}

RtcwInspectStep rtcw_cast_inspect_step(RtcwIdle& idle, const RtcwInspectNow& now) {
  using Step = RtcwInspectStep;
  if (now.has_enemy) return Step::kFight;
  if (!now.ready) return now.may_wait ? Step::kWait : Step::kIdle;
  if (now.distance >= kRtcwInspectReach || !now.settled) {
    idle.on_way = true;
    return Step::kMove;
  }
  if (!idle.on_way) return Step::kStay;
  idle.on_way = false;
  return now.dead ? Step::kBody : Step::kFriend;
}

}  // namespace shooters_edge::server
