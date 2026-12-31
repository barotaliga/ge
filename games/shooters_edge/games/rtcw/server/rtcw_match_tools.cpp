// Return to Castle Wolfenstein's syringe and pliers (rtcw_match_tools.hpp).
//
// ge:summary Return to Castle Wolfenstein's syringe and pliers traced and put to work
// ge:keywords rtcw match medic-syringe revive engineer pliers arm-dynamite defuse planted
// ge:skill shooter
// ge:test tests/rtcw_match_tools_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_tools.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"

namespace shooters_edge::server {

namespace {

gc::RtcwPlayerState& state_of(RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)];
}

int32_t side_of(const RtcwGameRules& r, int32_t slot) { return r.seats[size_t(slot)].team; }

// What `slot` reaches straight ahead from its eyes, `lean` counted, past the entity `past`.
RtcwTrace reached(RtcwGameRules& r, int32_t slot, float reach, bool lean, int32_t past,
                  int32_t also = 0) {
  const gc::RtcwPlayerState& ps = state_of(r, slot);
  const sh::ViewAxes way =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  const sh::Vec3f eye =
      sh::Vec3f{ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)} +
      way.right * (lean ? ps.lean : 0);
  return ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, eye + way.forward * reach,
                               past, gc::rtcw_mask_shot(false) | also);
}

void inject(RtcwGameRules& r, int32_t slot) {
  constexpr float kReach = 48, kOver = 8;
  constexpr int32_t kRevived = 2;
  RtcwTrace met = reached(r, slot, kReach, true, slot);
  if (met.start_solid) met = reached(r, slot, kOver, true, slot);
  const int32_t who = met.entity;
  const bool saves = met.fraction < 1 && rtcw_is_body(r, who) && who < int32_t(r.seats.size()) &&
                     state_of(r, who).move_type == gc::kRtcwMoveDead &&
                     !rtcw_match_in_limbo(r, who) && side_of(r, who) == side_of(r, slot);
  if (!saves) {
    ++state_of(r, slot).ammo_clip[gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMedicSyringe).clip_of];
    return;
  }
  rtcw_match_revive(r, who);
  r.out.push_back(
      {who, "cp \"You have been revived by [lof]" + r.seats[size_t(slot)].name + "!\n\""});
  RtcwEnt& told = rtcw_tell(r, r.game.ents[size_t(who)].r.origin, kRtcwSpEventSound);
  told.s.event_parm = rtcw_file_number(r, kRtcwSpTextSounds, "sound/multiplayer/vo_revive.wav");
  rtcw_match_score(r, slot, kRevived);
}

// Dynamite is armed: whoever dropped it and `slot` have their due, and all hear where it is.
void planted(RtcwGameRules& r, RtcwMissileInAir& m, int32_t slot) {
  constexpr int32_t kPlanted = 5;
  const RtcwEnt& e = r.game.ents[size_t(m.entity)];
  const int32_t side = side_of(r, slot);
  for (const size_t i : rtcw_grounds_in(r, e.r.origin + e.r.mins, e.r.origin + e.r.maxs)) {
    const RtcwGround& g = r.match.grounds[i];
    if (g.side == side) continue;
    rtcw_match_hears(r, r.game.ents[size_t(slot)].r.origin, g.side,
                     side == kRtcwTeamAxis ? "sound/multiplayer/axis/g-dynamite_planted.wav"
                                           : "sound/multiplayer/allies/a-dynamite_planted.wav");
    const std::string where = g.name.empty() ? "objective #0" : g.name;
    r.out.push_back({-1, "cp \"Dynamite planted near " + where + "!\" 1"});
    if (rtcw_is_body(r, m.shooter)) rtcw_match_score(r, m.shooter, kPlanted);
    m.shooter = slot;
    return;
  }
}

void arm(RtcwGameRules& r, RtcwMissileInAir& m, int32_t slot) {
  constexpr int32_t kWorkEach = 7, kWorkAll = 250, kLeft = 5, kFuseMs = 30000, kSettlesMs = 1000;
  const int32_t side = side_of(r, slot), now = r.game.level_time;
  if (r.game.ents[size_t(m.entity)].s.team - kRtcwUnarmedTeam != side) return;
  r.out.push_back({slot, "cp \"Arming dynamite...\" 1"});
  m.work += kWorkEach;
  if (m.work < kWorkAll) return;
  m.unarmed = false;
  m.work = kLeft;
  m.left_alone_until = now + kSettlesMs;  // the hand that armed it does not go on to defuse it
  m.bursts_ms = now + kFuseMs;
  RtcwEnt& e = r.game.ents[size_t(m.entity)];
  e.s.team = side;
  e.s.effect_times[0] = now;
  r.out.push_back({slot, "cp \"Dynamite is now armed with a 30 second timer!\" 1"});
  planted(r, m, slot);
}

void defuse(RtcwGameRules& r, RtcwMissileInAir& m, int32_t slot) {
  constexpr int32_t kWorkEach = 3, kWorkAll = 248, kDefused = 5;
  constexpr sh::Vec3f kNear{40, 40, 52};
  if (m.left_alone_until > r.game.level_time || m.work >= kWorkAll) return;
  m.work += kWorkEach;
  r.out.push_back({slot, "cp \"Defusing dynamite...\" 1"});
  if (m.work < kWorkAll) return;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(gc::kRtcwMpWeaponDynamite);
  ps.ammo_clip[row.clip_of] = std::min(ps.ammo_clip[row.clip_of] + 1, row.clip_most);
  const int32_t side = side_of(r, slot), was = r.game.ents[size_t(m.entity)].s.team;
  rtcw_missile_crushed(r, m.entity);
  if (was == side) return;
  const sh::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]};
  const std::vector<size_t> near = rtcw_grounds_in(r, at - kNear, at + kNear);
  if (near.empty()) return;
  const bool axis = side == kRtcwTeamAxis;
  if (std::ranges::any_of(near, [&](size_t i) { return r.match.grounds[i].side == side; }))
    rtcw_match_score(r, slot, kDefused);
  r.out.push_back({-1, std::string(axis ? "cp \"Axis" : "cp \"Allied") +
                           " engineer disarmed the Dynamite!\n\""});
  rtcw_match_hears(r, at, side,
                   axis ? "sound/multiplayer/axis/g-dynamite_defused.wav"
                        : "sound/multiplayer/allies/a-dynamite_defused.wav");
}

void work(RtcwGameRules& r, int32_t slot) {
  constexpr float kReach = 64;
  constexpr int32_t kNoImpact = 0x10;
  if (state_of(r, slot).persistant[kRtcwMpKeptMountedGun] != 0) return;
  const RtcwTrace first = reached(r, slot, kReach, false, slot, gc::kRtcwTrigger);
  if (first.fraction < 1 && rtcw_match_gun_mend(r, first.entity, slot)) return;
  RtcwTrace met = reached(r, slot, kReach, false, slot);
  // Someone standing over it is reached past.
  if (met.fraction < 1 && rtcw_is_body(r, met.entity)) {
    RtcwEnt& other = r.game.ents[size_t(met.entity)];
    const int32_t contents = std::exchange(other.r.contents, 0);
    met = reached(r, slot, kReach, false, slot);
    other.r.contents = contents;
  }
  if (met.fraction >= 1 || (met.surface_flags & kNoImpact) != 0) return;
  RtcwMissileInAir* m = rtcw_missile_at(r, met.entity);
  if (!m || !m->charge->laid) return;
  m->unarmed ? arm(r, *m, slot) : defuse(r, *m, slot);
}

}  // namespace

bool rtcw_match_use_tool(RtcwGameRules& r, int32_t slot) {
  const int32_t weapon = state_of(r, slot).weapon;
  if (weapon == gc::kRtcwMpWeaponMedicSyringe) {
    inject(r, slot);
  } else if (weapon == gc::kRtcwMpWeaponPliers) {
    work(r, slot);
  } else {
    return false;
  }
  return true;
}

}  // namespace shooters_edge::server
