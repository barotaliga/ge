// Return to Castle Wolfenstein's missiles in flight (rtcw_missile_path.hpp).
//
// ge:summary Return to Castle Wolfenstein's missiles in flight: advance, bounce, look ahead, throw
// ge:keywords rtcw missile grenade dynamite trajectory bounce predict throw
// ge:skill shooter
// ge:test tests/rtcw_missile_path_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

#include <algorithm>

#include "gen3/space.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::server {

namespace {

sh::Vec3f place_at(const RtcwFlight& f, int32_t ms) {
  float at[3];
  rtcw_path_at(f.path, ms, at);
  return {at[0], at[1], at[2]};
}

void set3(float (&out)[3], sh::Vec3f v) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

sh::Vec3f whole(sh::Vec3f v) {
  const auto cut = [](float f) { return static_cast<float>(static_cast<int32_t>(f)); };
  return {cut(v.x), cut(v.y), cut(v.z)};
}

// What each thing thrown by hand is.
struct Thrown {
  int32_t weapon;
  float speed;  // at its hardest
  float blast;
  int32_t flags;
};
constexpr Thrown kThrown[]{
    {gc::kRtcwWeaponGrenadeLauncher, 800, 150, kRtcwMissileBouncesHalf},
    {gc::kRtcwWeaponGrenadePineapple, 600, 300, kRtcwMissileBouncesHalf},
    {gc::kRtcwWeaponDynamite, 400, 400, kRtcwMissileBounceMask},
};
const Thrown& thrown(int32_t weapon) {
  for (const Thrown& t : kThrown) {
    if (t.weapon == weapon) return t;
  }
  return kThrown[0];
}

}  // namespace

RtcwFlight rtcw_missile_flight(const RtcwEnt& e) {
  RtcwFlight f;
  f.path = e.s.pos;
  f.at = e.r.origin;
  f.mins = e.r.mins;
  f.maxs = e.r.maxs;
  f.owner = e.r.owner;
  f.flags = e.s.flags & kRtcwMissileBounceMask;
  return f;
}

RtcwTrace rtcw_missile_advance(const RtcwGame& game, RtcwFlight& flight, int32_t now) {
  const sh::Vec3f to = place_at(flight, now);
  RtcwTrace hit;
  hit.end = to;
  if (game.space != nullptr)
    hit = ge::gen3::space_trace(*game.space, game.ents.data(), flight.at, flight.mins, flight.maxs,
                                to, flight.owner, gc::rtcw_mask_missile_shot(game.single()));
  if (hit.start_solid) hit.fraction = 0;
  flight.at = hit.end;
  return hit;
}

bool rtcw_missile_bounce(RtcwFlight& flight, const RtcwTrace& hit, const RtcwBounceAt& at) {
  constexpr float kHalf = 0.65F, kHeavy = 0.25F, kWater = 0.04F;
  constexpr float kFloor = 0.2F, kRests = 40;
  const sh::Vec3f came = rtcw_path_rate_at(flight.path, at.hit_ms);
  sh::Vec3f goes = came - hit.normal * (2 * sh::dot(came, hit.normal));
  if ((flight.flags & kRtcwMissileBouncesHalf) != 0) {
    const float dry = (flight.flags & kRtcwMissileBounces) != 0 ? kHeavy : kHalf;
    goes = goes * (at.under_water ? kWater : dry);
    if (hit.normal.z > kFloor && sh::length(goes) < kRests) {
      flight.path = {};
      set3(flight.path.base, hit.end);
      flight.at = hit.end;
      return false;
    }
  }
  flight.at = hit.end + hit.normal;
  flight.path.time = at.now;
  set3(flight.path.base, flight.at);
  set3(flight.path.delta, goes);
  return true;
}

RtcwMissileEnd rtcw_missile_foresee(const RtcwGame& game, RtcwFlight flight, int32_t now,
                                    int32_t fuse_ms, RtcwForesee what) {
  constexpr int32_t kStepMs = 100;
  const bool goes_on = what == RtcwForesee::kBurst && flight.bounces();
  flight.at = place_at(flight, now);
  for (int32_t t = now + kStepMs; t < fuse_ms; t += kStepMs) {
    const RtcwTrace hit = rtcw_missile_advance(game, flight, t);
    if (hit.fraction == 1) continue;
    if (hit.start_solid || (hit.surface_flags & kRtcwSurfaceSwallows) != 0) return {};
    if (!goes_on) return {flight.at, t, true};
    const auto into = static_cast<int32_t>(static_cast<float>(kStepMs) * hit.fraction);
    if (!rtcw_missile_bounce(flight, hit, {t - kStepMs + into, t, false})) break;
  }
  return {flight.at, fuse_ms, true};
}

float rtcw_grenade_blast(int32_t weapon) { return thrown(weapon).blast; }

float rtcw_throw_speed(int32_t weapon, float pitch) {
  constexpr float kSteepest = 50, kLeast = 0.1F, kUnderHarder = 1.3F;
  const float lift = std::clamp(-pitch, -kSteepest, kSteepest);
  const float speed = thrown(weapon).speed * std::max(lift / (2 * kSteepest) + 0.5F, kLeast);
  return pitch > 0 ? speed * kUnderHarder : speed;
}

RtcwFlight rtcw_grenade_throw(const RtcwGame& game, const RtcwThrower& who, int32_t weapon,
                              int32_t now) {
  constexpr float kSide = 20;
  constexpr float kUnderOut = 15, kUnderDown = 24;
  constexpr int32_t kAgoMs = 50;
  const Thrown& what = thrown(weapon);
  const bool underhand = who.view.x > 0;
  const auto [forward, right, up] = sh::angle_vectors(who.view);
  sh::Vec3f way{forward.x, forward.y, underhand ? 0 : forward.z + kThrowLift};
  way = way * (1 / std::max(sh::length(way), 1e-6F));

  const sh::Vec3f eye = who.origin + sh::Vec3f{0, 0, who.view_height};
  sh::Vec3f from = whole(eye + right * kSide);
  if (underhand) from = from + way * kUnderOut - sh::Vec3f{0, 0, kUnderDown};
  if (game.space != nullptr)
    from = ge::gen3::space_trace(*game.space, game.ents.data(), eye, {}, {}, from, who.slot,
                                 gc::rtcw_mask_shot(game.single()))
               .end;
  RtcwFlight f;
  f.path.kind = gc::kRtcwTrGravity;
  f.path.time = now - kAgoMs;
  set3(f.path.base, from);
  set3(f.path.delta, whole(way * rtcw_throw_speed(weapon, who.view.x)));
  f.at = from;
  f.owner = who.slot;
  f.flags = what.flags;
  return f;
}

}  // namespace shooters_edge::server
