// What a guest monster lets go (rtcw_guest_shots.hpp).
//
// ge:summary A guest monster's lines struck and told, its missiles sent off with its mark
// ge:keywords rtcw classic-remix sv_monsters guest-shots pellets rail lightning missile muzzle
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#include "shooters_edge/rtcw/server/rtcw_guest_shots.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kNoMarks = 0x10;  // a surface nothing leaves a mark on

struct Leaves {
  RtcwGameRules& r;
  const gc::RtcwGuestAttack& a;
  int32_t slot;
  int32_t attack;
  sh::Vec3f from;
  sh::ViewAxes way;  // of this shot, strayed already
};

struct Wound {
  int32_t body = 0, damage = 0;
  sh::Vec3f at;
};

float stray(RtcwGameRules& r) { return static_cast<float>(ge::core::range(r.dice, -1, 1)); }

// The place it fires from: the row's, off the middle its model has, turned as it stands.
sh::Vec3f muzzle(const RtcwGameRules& r, int32_t slot, const gc::RtcwGuest& row,
                 const gc::RtcwGuestAttack& a) {
  constexpr float kOwnFloor = -24;
  const RtcwEnt& e = r.game.ents[static_cast<size_t>(slot)];
  const float yaw = r.game.clients[static_cast<size_t>(slot)].view_angles[1];
  const sh::ViewAxes stands = sh::angle_vectors({0, yaw, 0});
  const sh::Vec3f middle = e.r.origin + sh::Vec3f{0, 0, kOwnFloor - row.floor};
  const sh::Vec3f gun = middle + stands.forward * a.muzzle[0] + stands.right * a.muzzle[1] +
                        sh::Vec3f{0, 0, a.muzzle[2]};
  const RtcwTrace wall = ge::gen3::space_trace(r.space, r.game.ents.data(), e.r.origin, {}, {}, gun,
                                               slot, gc::rtcw_mask_shot(true));
  return wall.fraction < 1 ? wall.end : gun;
}

// One line of the shot; where it ended.
sh::Vec3f line(const Leaves& s, sh::Vec3f along, std::vector<Wound>& wounds) {
  constexpr int kMostMet = 8;
  RtcwGameRules& r = s.r;
  const sh::Vec3f to = s.from + along * (s.a.reach > 0 ? s.a.reach : gc::kRtcwShotReach);
  sh::Vec3f from = s.from;
  int32_t past = s.slot;
  for (int met_so_far = 0; met_so_far < kMostMet; ++met_so_far) {
    const RtcwTrace met = ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                                                gc::rtcw_mask_shot(true));
    rtcw_campaign_bullet(r.game, r.campaign, {.from = s.slot, .start = from, .end = met.end});
    if (met.fraction >= 1) return met.end;
    const sh::Vec3f at = gc::rtcw_shot_mark(met.end, from);
    rtcw_dressing_shot(r, met);
    if ((met.surface_flags & kNoMarks) == 0) rtcw_round_marked(r, s.slot, along, met, at);
    if (rtcw_is_body(r, met.entity)) {
      if (rtcw_glances(r, met.entity)) return met.end;
      const auto had = std::find_if(wounds.begin(), wounds.end(),
                                    [&met](const Wound& w) { return w.body == met.entity; });
      if (had == wounds.end())
        wounds.push_back({met.entity, s.a.least, at});
      else
        had->damage += s.a.least;
      if (!s.a.pierces) return met.end;
    } else {
      const bool nearly = rtcw_break_nearly(r, met.entity, s.a.least);
      const bool broke =
          rtcw_break_harm(r, met.entity, s.slot, s.a.least, gc::kRtcwDeathMachinegun);
      if (!broke || !nearly) return met.end;
    }
    past = met.entity;
    from = at;
  }
  return from;
}

void told_line(const Leaves& s, sh::Vec3f end) {
  RtcwEnt& told = rtcw_tell(s.r, end, gc::kRtcwEventGuestLine);
  for (int i = 0; i < 3; ++i) told.s.origin2[i] = s.from[i];
  told.s.other_entity = s.slot;
  told.s.frame = s.a.bolt ? 1 : 0;
  told.r.sv_flags = kRtcwSvBroadcast;
}

void lines(const Leaves& s) {
  std::vector<Wound> wounds;
  sh::Vec3f end;
  for (int32_t n = 0; n < s.a.lines; ++n) {
    sh::Vec3f along = s.way.forward + s.way.right * (stray(s.r) * s.a.across);
    along = along + s.way.up * (stray(s.r) * s.a.up);
    end = line(s, along, wounds);
  }
  if (s.a.pierces || s.a.bolt) told_line(s, end);
  for (const Wound& w : wounds)
    rtcw_harm(s.r, {.target = w.body,
                    .attacker = s.slot,
                    .way = s.way.forward,
                    .at = w.at,
                    .damage = w.damage,
                    .cause = gc::kRtcwDeathMachinegun,
                    .headless = true});
}

void send(const Leaves& s, int32_t guest) {
  constexpr int32_t kLastsMs = 5000, kFuseMs = 2500;
  const gc::RtcwCharge& charge = s.a.charge;
  RtcwMissileInAir m;
  m.charge = &charge;
  m.load = {
      .strike = s.a.most, .blast = charge.blast, .reach = charge.reach, .speed = charge.speed};
  // one that bursts hurts by its burst alone
  if (charge.thrown && charge.blast > 0) m.load.strike = 0;
  m.shooter = s.slot;
  m.bursts_ms = s.r.game.level_time + (charge.thrown && charge.blast > 0 ? kFuseMs : kLastsMs);
  RtcwFlight go;
  const sh::Vec3f speed = s.way.forward * charge.speed + sh::Vec3f{0, 0, s.a.lift};
  go.owner = s.slot;
  go.flags = charge.thrown ? kRtcwMissileBouncesHalf : 0;
  go.path.kind = charge.thrown ? gc::kRtcwTrGravity : gc::kRtcwTrLinear;
  go.path.time = s.r.game.level_time;
  for (int i = 0; i < 3; ++i) {
    go.at[i] = go.path.base[i] = std::trunc(s.from[i]);
    go.path.delta[i] = std::trunc(speed[i]);
  }
  rtcw_missile_send(s.r, m, go).s.damage_flags = gc::rtcw_guest_missile(guest, s.attack);
}

void lets_go(RtcwGameRules& r, const RtcwGuestShot& shot) {
  const gc::RtcwGuest* row = rtcw_campaign_guest(r.campaign, shot.slot);
  if (row == nullptr) return;
  const gc::RtcwGuestAttack& a = row->attacks[static_cast<size_t>(shot.attack)];
  const sh::Vec3f from = muzzle(r, shot.slot, *row, a);
  sh::Vec3f to = shot.aim - from;
  sh::normalize(to);
  sh::ViewAxes way = sh::angle_vectors(ge::gen3::to_angles(to));
  way.forward = to + way.right * (stray(r) * a.aim_across) + way.up * (stray(r) * a.aim_up);
  sh::normalize(way.forward);
  const Leaves s{r, a, shot.slot, shot.attack, from, way};
  if (a.hit == gc::RtcwGuestHit::kLines)
    lines(s);
  else
    send(s, r.campaign.guests[static_cast<size_t>(shot.slot)].guest);
  rtcw_campaign_fired(r.game, r.campaign, shot.slot,
                      r.campaign.arms[static_cast<size_t>(shot.slot)].weapon);
}

}  // namespace

void rtcw_guest_shots(RtcwGameRules& r) {
  for (const RtcwGuestShot& shot : std::exchange(r.campaign.guest_shots, {})) lets_go(r, shot);
}

}  // namespace shooters_edge::server
