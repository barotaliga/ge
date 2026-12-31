// Where a single player character hides, hunts and waits (rtcw_cast_cover.hpp).
//
// ge:summary Return to Castle Wolfenstein's character cover: its place, the hunt along a trail
// ge:keywords rtcw cast cover hiding-place hunt trail ambush
// ge:skill shooter
// ge:test tests/rtcw_cast_cover_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_cover.hpp"

#include <cstddef>

#include "gen3/angles.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

float rtcw_cast_cover_left(const RtcwCover& c, sh::Vec3f origin) {
  constexpr float kHeightCounts = 0.2F;
  if (!c.has_place) return 0;
  sh::Vec3f way = c.place - origin;
  way.z *= kHeightCounts;
  return sh::length(way);
}

bool rtcw_cast_closes_in(sh::Vec3f origin, sh::Vec3f end, sh::Vec3f enemy) {
  constexpr float kNear = 128;
  const float apart = sh::length(enemy - origin);
  return apart < kNear && sh::length(enemy - end) < apart - 1;
}

bool rtcw_cast_runs_into(sh::Vec3f origin, sh::Vec3f velocity, sh::Vec3f enemy) {
  constexpr float kNear = 256, kMoving = 20, kTowards = 0.4F;
  sh::Vec3f to = enemy - origin;
  if (sh::normalize(to) >= kNear) return false;
  velocity.z = 0;
  const float speed = sh::normalize(velocity);
  return speed > kMoving && sh::dot(to, velocity) > kTowards;
}

void rtcw_cast_hunt_start(RtcwCover& c) {
  c.spot_until = 0;
  c.mark = 0;
  c.stop_until = 0;
}

RtcwHuntStep rtcw_cast_hunt_step(RtcwCover& c, const RtcwSeen& enemy, sh::Vec3f origin, int32_t now,
                                 sh::Vec3f& to) {
  constexpr float kReached = 32;
  constexpr int32_t kStopMs = 4000, kFirstTurnMs = 1000;
  const int32_t marks = enemy.trail_count;
  if (c.mark >= marks) c.mark = 0;  // seen again since, its trail is a new one
  to = marks > 0 ? enemy.trail[static_cast<size_t>(c.mark)] : enemy.seen_pos;
  if (c.stop_until != 0) return c.stop_until < now ? RtcwHuntStep::kAmbush : RtcwHuntStep::kStay;
  if (sh::length(to - origin) >= kReached || marks == 0) return RtcwHuntStep::kGo;
  if (c.mark + 1 < marks) {
    to = enemy.trail[static_cast<size_t>(++c.mark)];
    return RtcwHuntStep::kGo;
  }
  c.stop_until = now + kStopMs;
  c.turn_at = now + kFirstTurnMs;
  return RtcwHuntStep::kStay;
}

float rtcw_cast_hunt_turn(RtcwCover& c, float yaw, int32_t now, ge::core::Rng& rng) {
  constexpr int32_t kLeastMs = 700, kSpreadMs = 1000;
  constexpr float kLeast = 45, kSpread = 45;
  if (c.turn_at >= now) return yaw;
  c.turn_at = now + kLeastMs + ge::core::int_in(rng, 0, kSpreadMs - 1);
  const float turn = kLeast + kSpread * static_cast<float>(ge::core::next(rng));
  float to = yaw + (ge::core::int_in(rng, 0, 1) == 1 ? turn : -turn);
  while (to >= ge::gen3::kTurn) to -= ge::gen3::kTurn;
  while (to < 0) to += ge::gen3::kTurn;
  return to;
}

}  // namespace shooters_edge::server
