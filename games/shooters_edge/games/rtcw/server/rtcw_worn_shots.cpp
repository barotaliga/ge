// Another game's weapons fired (rtcw_worn_shots.hpp).
//
// ge:summary A borrowed weapon's shot let go: at once or after its wait, by its own game's code
// ge:keywords rtcw classic-remix worn-shots one-path discharge
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_worn_shots.hpp"

#include <algorithm>
#include <cstddef>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_worn_shot.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kZooming = 0x400000;  // of the entity flags: the binoculars are up

RtcwWornShot shot_of(RtcwGameRules& r, int32_t slot, const gc::RtcwWornArm& arm, int32_t shots) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  const float(&at)[3] = r.game.ents[size_t(slot)].s.pos.base;
  return {.r = r,
          .arm = arm,
          .slot = slot,
          .cause = r.game.single() ? gc::rtcw_sp_weapon(ps.weapon).death
                                   : gc::rtcw_mp_weapon(ps.weapon).death,
          .rounds = std::max(shots, 1),
          .eye = {at[0], at[1], at[2] + float(ps.view_height)},
          .view = view,
          .way = sh::angle_vectors(view)};
}

// Fired in the water, every round left goes at once, into the one who holds it as well.
bool let_go(RtcwGameRules& r, const RtcwWornShot& s) {
  constexpr int32_t kWaist = 2;
  constexpr float kPastPoints = 40, kFades = 0.5f;
  if (s.arm.let_go <= 0 || r.perils[size_t(s.slot)].depth < kWaist) return false;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(s.slot)];
  const gc::RtcwRelease release = r.set.release;
  const int32_t left = gc::rtcw_worn_rounds(ps, ps.weapon, release);
  gc::rtcw_worn_spend(ps, ps.weapon, release, left);
  const int32_t damage = (left + s.arm.cost) * s.arm.let_go;
  rtcw_blast(r, {.at = r.game.ents[size_t(s.slot)].r.origin,
                 .shooter = s.slot,
                 .damage = damage,
                 .reach = float(damage) + kPastPoints,
                 .fades = kFades,
                 .cause = s.cause});
  return true;
}

void strike(RtcwWornShot s) {
  switch (s.arm.of) {
    case gc::RtcwWornOf::kQuake:
      rtcw_fire_quake(s);
      break;
    case gc::RtcwWornOf::kQuake2:
      rtcw_fire_quake2(s);
      break;
    case gc::RtcwWornOf::kQuake3:
      rtcw_fire_quake3(s);
      break;
    case gc::RtcwWornOf::kNone:
      return;
  }
  s.deal();
}

const gc::RtcwWornArm* arm_of(const RtcwGameRules& r, int32_t weapon) {
  return gc::rtcw_worn_arm(gc::rtcw_worn(r.set.wear, r.set.release), weapon);
}

}  // namespace

bool rtcw_worn_fire(RtcwGameRules& r, int32_t slot, int32_t shots) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const bool cast = (r.game.ents[size_t(slot)].r.sv_flags & kRtcwSvCast) != 0;
  if (cast || (ps.entity_flags & kZooming) != 0) return false;
  const int32_t weapon = ps.weapon;
  const gc::RtcwWornArm* arm = arm_of(r, weapon);
  if (arm == nullptr) return false;
  if (arm->waits_ms > 0) {
    RtcwSeat& seat = r.seats[size_t(slot)];
    seat.strike_due = r.game.level_time + arm->waits_ms;
    seat.strike_weapon = weapon;
  } else if (const RtcwWornShot s = shot_of(r, slot, *arm, shots); !let_go(r, s)) {
    strike(s);
  }
  if (r.game.single()) rtcw_campaign_fired(r.game, r.campaign, slot, weapon);
  return true;
}

void rtcw_worn_frame(RtcwGameRules& r) {
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    RtcwSeat& seat = r.seats[size_t(slot)];
    if (seat.strike_due == 0) continue;
    gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
    const gc::RtcwWornArm* arm = arm_of(r, ps.weapon);
    const bool lives = seat.state == RtcwSeatState::kPlaying && ps.stats[gc::kRtcwStatHealth] > 0;
    if (!lives || arm == nullptr || arm->waits_ms == 0 || ps.weapon != seat.strike_weapon) {
      seat.strike_due = 0;
      continue;
    }
    if (r.game.level_time < seat.strike_due) continue;
    seat.strike_due = 0;
    if (gc::rtcw_worn_rounds(ps, ps.weapon, r.set.release) < arm->cost) continue;
    gc::rtcw_worn_spend(ps, ps.weapon, r.set.release, arm->cost);
    strike(shot_of(r, slot, *arm, 0));
  }
}

}  // namespace shooters_edge::server
