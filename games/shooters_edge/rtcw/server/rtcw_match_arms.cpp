// Return to Castle Wolfenstein's multiplayer guns on the server (rtcw_match_arms.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer rounds and stabs traced, marked and struck
// ge:keywords rtcw match arms bullet hitscan spread knife backstab scope recoil venom
// ge:skill shooter
// ge:test tests/rtcw_match_fight_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_arms.hpp"

#include <cmath>

#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_past.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_strikes.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_tools.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kNoMarks = 0x10;  // a surface nothing leaves a mark on

struct Aim {
  sh::Vec3f eye;
  sh::ViewAxes way;
};

// A round leaves the leaning eye, in whole units.
Aim aim_of(const RtcwGameRules& r, int32_t slot, bool scoped) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  const sh::Vec3f swayed =
      scoped ? gc::rtcw_sp_sway(view, r.aim_was[size_t(slot)], r.game.level_time) : view;
  const float(&at)[3] = r.game.ents[size_t(slot)].s.pos.base;
  const sh::Vec3f eye = sh::Vec3f{at[0], at[1], at[2] + float(ps.view_height)} +
                        sh::angle_vectors(view).right * ps.lean;
  return {{std::trunc(eye.x), std::trunc(eye.y), std::trunc(eye.z)}, sh::angle_vectors(swayed)};
}

RtcwTrace trace(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  return ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                               gc::rtcw_mask_shot(false));
}

int32_t way_byte(sh::Vec3f way) {
  const float d[3] = {way.x, way.y, way.z};
  return gc::protocol::direction_index(d);
}

void round_marked(RtcwGameRules& r, int32_t slot, sh::Vec3f along, const RtcwTrace& met,
                  sh::Vec3f at) {
  const bool body = rtcw_is_body(r, met.entity);
  RtcwEnt& told = rtcw_tell(r, at, body ? kRtcwSpEventFleshHit : kRtcwSpEventWallHit);
  told.s.other_entity = slot;
  if (body) {
    told.s.event_parm = met.entity;
    return;
  }
  sh::Vec3f thrown = along - met.normal * (2 * sh::dot(along, met.normal));
  sh::normalize(thrown);
  told.s.event_parm = way_byte(thrown);
  told.s.other_entity2 = gc::kRtcwEntityNone;
}

void shoot(RtcwGameRules& r, int32_t slot, const gc::RtcwGun& gun) {
  constexpr int kMostPanes = 8;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const bool in_air = ps.ground_entity == gc::kRtcwEntityNone;
  const Aim aim = aim_of(r, slot, gun.scoped);
  // A scoped round strays only as its scope sways, and carries twice as far.
  const float reach = gun.scoped ? 2 * gc::kRtcwShotReach : gc::kRtcwShotReach;
  const float stray =
      gun.scoped ? 0 : gun.stray * gc::rtcw_mp_shake(gun, r.aim_was[size_t(slot)], in_air);
  const auto across = float(ge::core::range(r.dice, -1, 1));
  const auto up = float(ge::core::range(r.dice, -1, 1));
  const sh::Vec3f end = aim.eye + aim.way.forward * reach + aim.way.right * (across * stray) +
                        aim.way.up * (up * stray);
  const int32_t cause = gc::rtcw_mp_weapon(gun.weapon).death;
  sh::Vec3f from = aim.eye;
  int32_t past = slot;
  for (int pane = 0; pane < kMostPanes; ++pane) {
    const RtcwTrace met = rtcw_match_round_met(r, slot, from, end, past);
    // A round into the sky or into nothing is told too: its streak is seen.
    const sh::Vec3f at = gc::rtcw_shot_mark(met.end, from);
    round_marked(r, slot, aim.way.forward, met, at);
    if (rtcw_is_body(r, met.entity)) {
      rtcw_match_harm(r, {.target = met.entity,
                          .attacker = slot,
                          .way = aim.way.forward,
                          .at = at,
                          .damage = gun.damage,
                          .cause = cause});
      return;
    }
    // It goes on through what it breaks, and through what the next like it would.
    if (!rtcw_break_harm(r, met.entity, slot, gun.damage, cause) ||
        !rtcw_break_nearly(r, met.entity, gun.damage))
      return;
    past = met.entity;
    from = at;
  }
}

void stab(RtcwGameRules& r, int32_t slot, const gc::RtcwGun& gun) {
  constexpr float kAside = 6, kBelow = 4, kBehind = 0.9f;
  constexpr int32_t kMostLuck = 4;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const Aim aim{r.game.ents[size_t(slot)].r.origin + sh::Vec3f{0, 0, float(ps.view_height)},
                sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]})};
  const sh::Vec3f hand = aim.eye + aim.way.right * kAside - aim.way.up * kBelow;
  const sh::Vec3f from{std::trunc(hand.x), std::trunc(hand.y), std::trunc(hand.z)};
  const RtcwTrace met = trace(r, from, from + aim.way.forward * gc::kRtcwKnifeReach, slot);
  if (met.fraction >= 1 || (met.surface_flags & kNoMarks) != 0) return;
  const bool body = rtcw_is_body(r, met.entity);
  RtcwEnt& told = rtcw_tell(r, met.end, body ? kRtcwSpEventBladeHit : kRtcwSpEventBladeMiss);
  told.s.other_entity = met.entity;
  told.s.event_parm = way_byte(met.normal);
  told.s.weapon = gun.weapon;
  const int32_t luck = ge::core::int_in(r.dice, 0, kMostLuck);
  if (!body) {
    rtcw_break_harm(r, met.entity, slot, gc::rtcw_mp_knife_damage(false, luck),
                    gc::kRtcwMpDeathKnife);
    return;
  }
  const float(&view)[3] = r.game.clients[size_t(met.entity)].view_angles;
  const sh::Vec3f faces = sh::angle_vectors({view[0], view[1], view[2]}).forward;
  const bool behind = sh::dot(aim.way.forward, faces) > kBehind;
  rtcw_match_harm(r, {.target = met.entity,
                      .attacker = slot,
                      .at = met.end,
                      .damage = gc::rtcw_mp_knife_damage(behind, luck),
                      .cause = behind ? gc::kRtcwMpDeathKnifeBehind : gc::kRtcwMpDeathKnife,
                      .staggers = true});
}

// The venom gun's streaks, which each client strays by the same number.
void streaks_told(RtcwGameRules& r, int32_t slot) {
  constexpr float kStreak = 4096;
  const Aim aim = aim_of(r, slot, false);
  RtcwEnt& told = rtcw_tell(r, aim.eye, kRtcwSpEventVenom);
  const sh::Vec3f far = aim.way.forward * kStreak;
  told.s.origin2[0] = std::trunc(far.x);
  told.s.origin2[1] = std::trunc(far.y);
  told.s.origin2[2] = std::trunc(far.z);
  told.s.event_parm = ge::core::int_in(r.dice, 0, 255);
  told.s.other_entity = slot;
}

}  // namespace

void rtcw_match_fire(RtcwGameRules& r, int32_t slot) {
  if (rtcw_match_call_artillery(r, slot) || rtcw_match_use_tool(r, slot)) return;
  const int32_t weapon = r.game.clients[size_t(slot)].weapon;
  if (weapon == gc::kRtcwMpWeaponFlamethrower) {
    rtcw_match_flames_fire(r, slot);
    return;
  }
  const gc::RtcwGun* gun = gc::rtcw_mp_gun(weapon);
  if (!gun) {
    if (!rtcw_match_launch(r, slot)) rtcw_match_throw_pack(r, slot);
    return;
  }
  if (weapon == gc::kRtcwMpWeaponKnife) {
    stab(r, slot, *gun);
    return;
  }
  if (weapon == gc::kRtcwMpWeaponVenom) streaks_told(r, slot);
  shoot(r, slot, *gun);
  if (!gun->scoped) return;
  RtcwSeat& seat = r.seats[size_t(slot)];
  seat.recoil.aside = float(ge::core::range(r.dice, -0.5, 0.5));
  seat.recoil_until = r.game.level_time + gc::kRtcwRecoilMs;
}

void rtcw_match_recoil(RtcwGameRules& r, int32_t slot, const gc::RtcwCommand& cmd) {
  const RtcwSeat& seat = r.seats[size_t(slot)];
  const int32_t left = seat.recoil_until - r.game.level_time;
  if (left < 0 || seat.recoil_until == 0) return;
  const auto up = float(ge::core::range(r.dice, 0, 1));
  const auto side = float(ge::core::range(r.dice, -1, 1));
  const sh::Vec3f thrown =
      gc::rtcw_mp_recoil_step(seat.recoil.aside, gc::kRtcwRecoilMs - left, up, side);
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  for (int i = 0; i < 3; ++i) {
    ps.view_angles[i] += (&thrown.x)[i];
    ps.delta_angles[i] = (gc::rtcw_angle_to_short(ps.view_angles[i]) - cmd.angles[i]) & 65535;
  }
}

}  // namespace shooters_edge::server
