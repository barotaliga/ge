// Return to Castle Wolfenstein's multiplayer throws and rockets (rtcw_match_missiles.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer throw, rocket launch and blast shake
// ge:keywords rtcw match grenade pineapple dynamite panzerfaust throw rocket shake charge-bar
// ge:skill shooter
// ge:test tests/rtcw_match_missiles_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/num_text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kAgoMs = 50;  // it is this far on its way already when first seen

sh::Vec3f whole(sh::Vec3f v) { return {std::trunc(v.x), std::trunc(v.y), std::trunc(v.z)}; }

void put(float (&to)[3], sh::Vec3f from) {
  to[0] = from.x;
  to[1] = from.y;
  to[2] = from.z;
}

RtcwFlight flight_from(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f speed, int32_t kind) {
  RtcwFlight go;
  go.at = from;
  go.path.kind = kind;
  go.path.time = r.game.level_time - kAgoMs;
  put(go.path.base, from);
  put(go.path.delta, whole(speed));
  return go;
}

// How hard a throw at `lift` degrees above level goes, of the most: half of it level.
float force_at(float lift) {
  constexpr float kSteepest = 50, kLeast = 0.1f;
  return std::max(std::clamp(lift, -kSteepest, kSteepest) / (2 * kSteepest) + 0.5f, kLeast);
}

}  // namespace

RtcwFlight rtcw_match_throw(const RtcwGameRules& r, int32_t slot, const gc::RtcwCharge& charge,
                            sh::Vec3f view) {
  constexpr float kMostLoft = 0.5f, kLoftGone = 30, kHarder = 0.3f, kOut = 8, kDown = 8;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::ViewAxes look = sh::angle_vectors(view);
  // It is lofted, the less so the higher the hand aims already, and thrown harder with the loft.
  const float lift = -view.x;
  const float loft = 1 - std::clamp(lift, 0.0f, kLoftGone) / kLoftGone;
  sh::Vec3f way = look.forward + sh::Vec3f{0, 0, kMostLoft * loft};
  sh::normalize(way);
  const sh::Vec3f body = r.game.ents[size_t(slot)].r.origin;
  const sh::Vec3f eye = body + sh::Vec3f{0, 0, float(ps.view_height)};
  const sh::Vec3f hand = whole(eye + look.right * charge.aside) + way * kOut;
  sh::Vec3f from = whole(hand - sh::Vec3f{0, 0, kDown});
  // Nothing is thrown through a wall: it starts on this side of one.
  const float half = charge.laid ? 12.0f : 4.0f, top = charge.laid ? 20.0f : 6.0f;
  const RtcwTrace wall =
      ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {-half, -half, 0}, {half, half, top},
                            from, slot, gc::rtcw_mask_shot(false));
  if (wall.fraction < 1) from = gc::rtcw_shot_mark(wall.end, eye);
  const float speed = charge.speed * force_at(lift) * (1 + kHarder * loft);
  RtcwFlight go = flight_from(r, from, way * speed, gc::kRtcwTrGravity);
  go.owner = slot;
  go.flags = kRtcwMissileBounceMask;
  return go;
}

namespace {

// The thrown `charge` out of the hand of `slot`, its fuse as far on as it was there.
void let_fly(RtcwGameRules& r, int32_t slot, const gc::RtcwCharge& charge, const RtcwFlight& go) {
  constexpr int32_t kUnlitMs = 2500, kUnarmedMs = 16500, kCallsMs = 4000;
  const bool smoke = charge.weapon == gc::kRtcwMpWeaponSmokeGrenade;
  const int32_t left = std::exchange(r.game.clients[size_t(slot)].grenade_time_left, 0);
  RtcwMissileInAir m;
  m.charge = &charge;
  m.load = {0, charge.blast, charge.reach, charge.speed};
  m.shooter = slot;
  m.unarmed = charge.laid;
  m.calls = smoke;
  m.bursts_ms = r.game.level_time + (smoke         ? kCallsMs
                                     : charge.laid ? kUnarmedMs
                                     : left != 0   ? left
                                                   : kUnlitMs);
  RtcwEnt& e = rtcw_missile_send(r, m, go);
  if (smoke) {
    e.s.other_entity2 = r.seats[size_t(slot)].team == kRtcwTeamAxis ? 1 : 0;  // its colour
    rtcw_match_hears(r, e.r.origin, 0, "sound/multiplayer/airstrike_01.wav");
  }
  if (!charge.laid) return;
  e.s.team = r.seats[size_t(slot)].team + kRtcwUnarmedTeam;
  e.r.mins = {-12, -12, 0};
  e.r.maxs = {12, 12, 20};
  ge::gen3::space_link(r.space, e);
  r.out.push_back({slot, "cp \"Dynamite is set, but NOT armed!\""});
}

}  // namespace

bool rtcw_match_launch(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kRocketMs = 20000;
  constexpr float kKick = 64;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const gc::RtcwCharge* charge = gc::rtcw_mp_charge(ps.weapon);
  if (!charge) return false;
  const int32_t now = r.game.level_time;
  const bool smoke = charge->weapon == gc::kRtcwMpWeaponSmokeGrenade;
  if (smoke && now - ps.class_weapon_time < r.set.lieutenant_charge_ms / 2) return true;
  if (!charge->thrown || charge->laid || smoke)
    ps.class_weapon_time = now;  // the charge bar, empty
  if (!charge->thrown) {
    RtcwMissileInAir m;
    m.charge = charge;
    m.load = {charge->blast, charge->blast, charge->reach, charge->speed};
    m.shooter = slot;
    const sh::ViewAxes look =
        sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
    const sh::Vec3f eye =
        r.game.ents[size_t(slot)].r.origin + sh::Vec3f{0, 0, float(ps.view_height)};
    m.bursts_ms = now + kRocketMs;
    rtcw_missile_send(r, m,
                      flight_from(r, whole(eye + look.right * charge->aside),
                                  look.forward * charge->speed, gc::kRtcwTrLinear));
    for (int i = 0; i < 3; ++i) ps.velocity[i] -= look.forward[i] * kKick;
    return true;
  }
  const sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  let_fly(r, slot, *charge, rtcw_match_throw(r, slot, *charge, view));
  return true;
}

void rtcw_match_drop_live(RtcwGameRules& r, int32_t slot) {
  constexpr float kTossed = 160, kOver = 40;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const gc::RtcwCharge* charge = gc::rtcw_mp_charge(ps.weapon);
  if (!charge || !charge->thrown || charge->laid || ps.grenade_time_left == 0) return;
  const auto x = float(ge::core::range(r.dice, -1, 1));
  const auto y = float(ge::core::range(r.dice, -1, 1));
  const auto z = float(ge::core::range(r.dice, 0, 1));
  RtcwFlight go = flight_from(r, r.game.ents[size_t(slot)].r.origin + sh::Vec3f{0, 0, kOver},
                              sh::Vec3f{x, y, z} * kTossed, gc::kRtcwTrGravity);
  go.owner = slot;
  go.flags = kRtcwMissileBounceMask;
  let_fly(r, slot, *charge, go);
}

void rtcw_match_shake(RtcwGameRules& r, sh::Vec3f at, float reach) {
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    if (seat.state != RtcwSeatState::kPlaying || seat.team == kRtcwTeamSpectator ||
        rtcw_match_in_limbo(r, slot))
      continue;
    const float far = sh::length(r.game.ents[size_t(slot)].r.origin - at);
    if (far > reach) continue;
    r.out.push_back({slot, "shake " + ge::core::num::to_fixed(double(1 - far / reach), 4)});
  }
}

}  // namespace shooters_edge::server
