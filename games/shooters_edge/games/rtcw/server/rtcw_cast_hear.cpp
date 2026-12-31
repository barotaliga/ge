// Return to Castle Wolfenstein's character hearing (rtcw_cast_hear.hpp).
//
// ge:summary Return to Castle Wolfenstein's character hearing: bullets and noises, and looking into
// ge:summary them
// ge:keywords rtcw cast hearing bullet-impact audible-event noise hunt-look
// ge:skill shooter
// ge:test tests/rtcw_cast_hear_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_hear.hpp"

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
namespace gc = ge::classic;
namespace core = ge::core;

// The reaction delays (ms): least and spread, for a bullet and for a noise.
struct Delay {
  int32_t least, spread;
};
constexpr Delay kBulletDelay{100, 200};
constexpr Delay kNoiseDelay{200, 300};

// Looking into a bullet (ms): other bullets ignored at its start and while it goes on, the wait
// while it turns, and the wait after turning back.
struct ImpactTimes {
  int32_t ignore_start, ignore_going, turning_wait, watch_wait;
};
constexpr ImpactTimes kImpact{5000, 800, 1000, 3500};

// The look round at a noise: the hold (least, spread, ms) and the turn (least, spread, degrees).
struct HuntLook {
  int32_t hold_least, hold_spread;
  float turn_least, turn_spread;
};
constexpr HuntLook kHunt{700, 1000, 45, 45};

constexpr float kNoiseReach = 64;

float on_grid(float a) {
  return ge::gen3::kTurn / (1 << 16) * static_cast<float>(gc::rtcw_angle_to_short(a));
}

}  // namespace

bool rtcw_cast_hears_bullet(const RtcwBulletEar& ear, sh::Vec3f start, sh::Vec3f end, bool joined) {
  if (sh::length(end - ear.origin) <= ear.inner) return joined;
  const sh::Vec3f line = end - start;
  const float along = sh::dot(line, line);
  if (along == 0) return false;
  const sh::Vec3f near = start + line * (sh::dot(ear.origin - start, line) / along);
  if (sh::dot(near - start, line) < 0) return false;  // fired away from it
  return sh::length(near - ear.origin) <= ear.inner * 0.5F;
}

bool rtcw_cast_hears_noise(const RtcwNoiseEar& ear, sh::Vec3f at, float range, bool joined) {
  const sh::Vec3f d = at - ear.origin;
  const float apart = sh::dot(d, d);
  float reach = range * ear.scale;
  if (apart > reach * reach) return false;
  if (!joined) reach *= ear.unseen_scale;
  return apart <= reach * reach;
}

int32_t rtcw_cast_hear_delay(RtcwHeard what, core::Rng& rng) {
  const Delay& d = what == RtcwHeard::kBullet ? kBulletDelay : kNoiseDelay;
  return d.least + core::int_in(rng, 0, d.spread - 1);
}

void rtcw_cast_impact_start(RtcwHearing& h, int32_t now) {
  h.impact_ignore_until = now + kImpact.ignore_start;
  h.wait_until = now + kImpact.turning_wait;
  h.turning = true;
  h.look_back = true;
}

RtcwImpactStep rtcw_cast_impact_step(RtcwHearing& h, bool facing, int32_t now) {
  h.impact_ignore_until = now + kImpact.ignore_going;
  if (h.turning) {
    h.wait_until = now + kImpact.turning_wait;
    if (facing) h.turning = false;
    return RtcwImpactStep::kTurn;
  }
  if (h.look_back) {
    h.look_back = false;
    h.wait_until = now + kImpact.watch_wait;
    return RtcwImpactStep::kLookBack;
  }
  return h.wait_until < now ? RtcwImpactStep::kDone : RtcwImpactStep::kWatch;
}

RtcwNoiseStep rtcw_cast_noise_step(RtcwHearing& h, const RtcwNoiseNow& now, float& ideal_yaw,
                                   core::Rng& rng) {
  if (now.has_enemy) return RtcwNoiseStep::kFight;
  if (h.looking) return h.wait_until <= now.now ? RtcwNoiseStep::kDone : RtcwNoiseStep::kLook;
  if (!(now.distance < kNoiseReach && now.settled)) {
    h.on_way = true;
    return RtcwNoiseStep::kMove;
  }
  if (h.on_way) {
    h.on_way = false;
    return RtcwNoiseStep::kArrived;
  }
  rtcw_cast_hunt_look(h, ideal_yaw, now.now, rng);
  return h.wait_until < now.now ? RtcwNoiseStep::kDone : RtcwNoiseStep::kLook;
}

void rtcw_cast_hunt_look(RtcwHearing& h, float& ideal_yaw, int32_t now, core::Rng& rng) {
  if (h.hunt_look_at >= now) return;
  h.hunt_look_at = now + kHunt.hold_least + core::int_in(rng, 0, kHunt.hold_spread - 1);
  const float turn = kHunt.turn_least + static_cast<float>(core::next(rng)) * kHunt.turn_spread;
  const float side = core::int_in(rng, 0, 1) == 0 ? -1.0F : 1.0F;
  ideal_yaw = on_grid(ideal_yaw + turn * side);
}

}  // namespace shooters_edge::server
