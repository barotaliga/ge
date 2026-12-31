// Dead characters pushed down stairs and out of walls (rtcw_game_corpses.hpp).
//
// ge:summary Dead characters' speed between moves: slippery floors, a head behind a wall
// ge:keywords rtcw corpse dead push slide slippery stairs wall rtcw_corpse_pushed
// ge:skill shooter
// ge:test tests/rtcw_body_joints_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_corpses.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/server/rtcw_body_joints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

sh::Vec3f whole(sh::Vec3f v) {
  const float size = sh::length(v);
  return size > 0 ? v * (1 / size) : v;
}

// The way down of the slippery floor under the body, one long; none on any other floor.
sh::Vec3f slope_under(const RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kSlippery = 0x4000000;
  constexpr int32_t kWest = 0x8000000, kNorth = 0x10000000, kEast = 0x20000000, kSouth = 0x40000000;
  constexpr float kReach = 0.25f;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f at = vec(ps.origin);
  const RtcwTrace floor =
      g3::space_trace(r.space, r.game.ents.data(), at, vec(ps.mins), vec(ps.maxs),
                      at - sh::Vec3f{0, 0, kReach}, slot, gc::kRtcwMaskDeadSolid);
  if (floor.fraction >= 1 || (floor.surface_flags & kSlippery) == 0) return {};
  const auto marked = [&](int32_t bit) { return (floor.surface_flags & bit) != 0 ? 1.0f : 0.0f; };
  return whole({marked(kEast) - marked(kWest), marked(kNorth) - marked(kSouth), 0});
}

RtcwTrace line(const RtcwGameRules& r, int32_t slot, sh::Vec3f from, sh::Vec3f to) {
  return g3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, slot, gc::kRtcwMaskSolid);
}

// The push that brings its head out from behind a wall.
sh::Vec3f out_of_wall(const RtcwGameRules& r, int32_t slot, const gc::RtcwJointAt& head) {
  constexpr float kFast = 100, kPush = 80, kLift = 3, kCrown = 12;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const RtcwSightWorld sight = rtcw_campaign_sight(r.game);
  const sh::Vec3f speed = vec(ps.velocity), at = vec(ps.origin);
  if (sh::length(speed) >= kFast || !sight.joined(sight.ctx, at, vec(r.game.clients[0].origin)))
    return {};
  const sh::Vec3f from = at + sh::Vec3f{0, 0, ps.mins[2] + kLift};
  sh::Vec3f crown = rtcw_joint_up(head, kCrown) + sh::Vec3f{0, 0, kLift};
  crown.z = std::max(crown.z, from.z);
  const RtcwTrace t = line(r, slot, from, crown);
  if (t.start_solid || t.fraction >= 1) return {};
  const sh::Vec3f push = whole({from.x - crown.x, from.y - crown.y, 0}) * kPush;
  return sh::dot(push, speed) < 0 ? sh::Vec3f{} : push;
}

}  // namespace

void rtcw_corpse_pushed(RtcwGameRules& r, int32_t slot) {
  constexpr float kSlides = 32, kFastest = 100;
  constexpr int32_t kLooksForMs = 5000;
  const gc::RtcwJointAt* head = rtcw_joint(r.game, slot, RtcwJoint::kHead);
  if (head == nullptr) return;
  RtcwLife& life = r.campaign.lives[size_t(slot)];
  float(&speed)[3] = r.game.clients[size_t(slot)].velocity;
  const sh::Vec3f down = life.rests ? sh::Vec3f{} : slope_under(r, slot);
  if (sh::length(down) > 0) {
    const sh::Vec3f at = rtcw_joint_up(*head, 0);
    const RtcwTrace t = line(r, slot, at, at + sh::Vec3f{0, 0, 1});
    life.rests = t.start_solid || t.fraction < 1;
    if (life.rests) return;
    speed[0] += down.x * kSlides;
    speed[1] += down.y * kSlides;
    return;
  }
  if (life.died_at != 0 && life.died_at < r.game.level_time - kLooksForMs) return;
  // Nobody minds a head in a wall where the player cannot see it.
  const sh::Vec3f at = r.game.ents[size_t(slot)].r.origin;
  if (sh::length(vec(speed)) >= kFastest || !rtcw_sees(r.game.sight, at, r.game.ents[0].r.origin))
    return;
  const sh::Vec3f push = out_of_wall(r, slot, *head);
  if (sh::length(push) <= 0) return;
  life.rests = true;
  sh::Vec3f now = vec(speed) + push;
  if (sh::length(now) > kFastest) now = whole(now) * kFastest;
  for (int i = 0; i < 3; ++i) speed[i] = now[i];
}

}  // namespace shooters_edge::server
