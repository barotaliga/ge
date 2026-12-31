// The tester's guns (rtcw_tester_guns.hpp).
//
// ge:summary Return to Castle Wolfenstein's guns by distance and foe, their stray, sway and dodges
// ge:keywords rtcw tester gun-by-distance solo_gun bot_weapon aim stray sway dodge mounted-gun
// ge:keywords worn-arms sv_wear
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_tester_guns.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_choice.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_things.hpp"

namespace shooters_edge::server {
namespace {

constexpr float kSees = 3000;
constexpr float kFar = 500, kFarStill = 350;  // where the far guns come out, and go away again
constexpr float kHears = 500;                 // how near a tough one is for him to be ready for it
constexpr float kAtGun = 0.35f, kFought = 0.8f;
constexpr float kWide = 16, kHeadWide = 7;  // the half width of a body, and of a head and a little
constexpr float kClose = 300;               // nearer than this he does not wait
constexpr float kScopeDares = 1.5f;         // a scope takes too long to settle for less
constexpr int32_t kSteady = 12;             // an aim spread as good as settled
constexpr float kDodgeWithin = 1.2f, kDodgeClear = 100;  // seconds, and units past him
constexpr float kStrayAt = 8192;                         // the range a gun's stray is given at
constexpr int32_t kStout = 160, kGiant = 600;            // over a guard, a walking corpse
constexpr float kBlast = 240, kBlastStill = 215;         // where a rocket does him no harm
constexpr float kTeslaReach = 600;
constexpr float kComesFrom = 1200;  // from where it is soon upon him
constexpr float kFirstFrom = 600;   // no nearer than this a rocket before the big gun
constexpr float kLittleLeft = 0.6f;
constexpr float kUnderTop = 6;            // of its box, where the head is
constexpr float kRunOut = 72, kLow = 72;  // how far a step carries him, and a drop he takes

constexpr std::array<int32_t, 9> kNearGuns = {
    gc::kRtcwWeaponThompson, gc::kRtcwWeaponMp40,   gc::kRtcwWeaponSten,
    gc::kRtcwWeaponFg42,     gc::kRtcwWeaponVenom,  gc::kRtcwWeaponColt,
    gc::kRtcwWeaponLuger,    gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand};
constexpr std::array<int32_t, 11> kFarGuns = {
    gc::kRtcwWeaponFg42scope, gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponFg42,
    gc::kRtcwWeaponMauser,    gc::kRtcwWeaponGarand,      gc::kRtcwWeaponMp40,
    gc::kRtcwWeaponColt,      gc::kRtcwWeaponThompson,    gc::kRtcwWeaponLuger,
    gc::kRtcwWeaponSten,      gc::kRtcwWeaponVenom};

bool has(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return (ps.weapons[weapon / 32] & (1 << (weapon % 32))) != 0;
}
bool loaded(const gc::RtcwPlayerState& ps, int32_t gun) {
  return has(ps, gun) && (ps.ammo[size_t(gc::rtcw_sp_ammo_slot(gun))] > 0 ||
                          ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))] > 0);
}

int32_t rounds(const gc::RtcwPlayerState& ps, int32_t gun) {
  return ps.ammo[size_t(gc::rtcw_sp_ammo_slot(gun))] +
         ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))];
}

// Whether little is in `gun` and he has more to put into it.
bool wants_loading(const gc::RtcwPlayerState& ps, int32_t gun) {
  const int32_t in_it = ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))];
  return has(ps, gun) && ps.ammo[size_t(gc::rtcw_sp_ammo_slot(gun))] > 0 &&
         float(in_it) < kLittleLeft * float(gc::rtcw_sp_weapon(gun).clip_most);
}

sh::Vec3f place(const RtcwGameRules& r, int32_t who) { return r.game.ents[size_t(who)].r.origin; }

// Whether a rocket sent off below his eye gets to `who`: it meets an edge that his eye sees over.
bool gets_to(const RtcwGameRules& r, int32_t slot, int32_t who) {
  const sh::Vec3f lo{-4, -4, -24}, hi{4, 4, 0};
  const RtcwTrace t = ge::gen3::space_trace(
      r.space, r.game.ents.data(), rtcw_tester_eye(r.game.clients[size_t(slot)]), lo, hi,
      rtcw_tester_chest(r, who), slot, gc::rtcw_mask_shot(true));
  return t.fraction == 1 || t.entity == who;
}

// One row a weapon, by its number: what the player's own judgement reads. The chosen gun's are
// apart, and so are those of another game's weapons, chosen by that game's numbers alone.
enum class Listed : uint8_t { kCarried, kChosen, kWorn };
using Rows = std::array<sb::BotWeapon, size_t(gc::kRtcwWeaponMonsterAttack1)>;
Rows rows_of(Listed as) {
  Rows rows;
  for (int32_t w = 1; w < int32_t(rows.size()); ++w) {
    sb::BotWeapon& b = rows[size_t(w)];
    b.bit = 1 << w;
    b.number = w;
    b.range = kSees;
    b.curve = as != Listed::kCarried ? sb::WeaponCurve::rail : sb::WeaponCurve::scatter;
    if (w == gc::kRtcwWeaponKnife) b.curve = sb::WeaponCurve::blade;
    if (w == gc::kRtcwWeaponPanzerfaust && as != Listed::kWorn) {
      b.curve = as == Listed::kChosen ? sb::WeaponCurve::rocket : sb::WeaponCurve::kept;
      b.blast = true;
      b.shot_speed = gc::rtcw_sp_charge(w)->speed;
    }
  }
  return rows;
}
const sb::BotWeapon& row_of(int32_t weapon, Listed as) {
  static const std::array<Rows, 3> kRows = {rows_of(Listed::kCarried), rows_of(Listed::kChosen),
                                            rows_of(Listed::kWorn)};
  return kRows[size_t(as)][size_t(weapon)];
}

}  // namespace

RtcwTesterFoe rtcw_tester_foe(const RtcwGameRules& r, int32_t slot, int32_t before) {
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  RtcwTesterFoe best, near;
  float least = kSees;
  // Up a ladder he has his gun ready for whoever waits at its top.
  const bool climbs = (r.game.clients[size_t(slot)].move_flags & gc::kRtcwFlagLadder) != 0;
  for (int32_t i = 0; i < kRtcwGameClients; ++i) {
    if (i == slot || !rtcw_tester_enemy(r, i)) continue;
    const gc::RtcwPlayerState& his = r.game.clients[size_t(i)];
    RtcwTesterFoe foe{.slot = i,
                      .stands = his.stats[gc::kRtcwStatMaxHealth],
                      .brawls = rtcw_tester_arms(r, i) > 0,
                      .away = sh::length(rtcw_tester_chest(r, i) - eye)};
    // He hears it before he sees it, and the big gun takes too long to come out once they meet.
    if (foe.away < kHears && foe.stands > near.stands &&
        (climbs || i == before || r.campaign.moods[size_t(i)].enemy == slot))
      near = foe;
    float counts = foe.away;
    if (his.persistant[kRtcwKeptMountedGun] != 0) counts *= kAtGun;
    if (i == before) counts *= kFought;
    if (foe.away >= kSees || counts >= least) continue;
    const auto shown = [&](sh::Vec3f at) {
      const RtcwTrace t = ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, at, slot,
                                                gc::rtcw_mask_shot(true));
      return t.fraction == 1 || t.entity == i;
    };
    const RtcwShared& box = r.game.ents[size_t(i)].r;
    if (!shown(rtcw_tester_chest(r, i)) &&
        !shown(box.origin + sh::Vec3f{0, 0, box.maxs.z - kUnderTop}))
      continue;
    least = counts;
    foe.shows = true;
    foe.head =
        !rtcw_tester_scoped(r.game.clients[size_t(slot)].weapon) && rtcw_tester_heads(r, slot, i);
    best = foe;
  }
  // A tough one that is nearly upon him comes before a man in sight.
  const bool nearer = best.slot < 0 || (near.stands >= kStout && best.stands < kStout);
  RtcwTesterFoe foe = nearer ? near : best;
  foe.open = foe.stands >= kGiant && gets_to(r, slot, foe.slot);
  return foe;
}

bool rtcw_tester_scoped(int32_t weapon) {
  const gc::RtcwGun* gun = gc::rtcw_sp_gun(weapon);
  return gun != nullptr && gun->scoped;
}

sh::Vec3f rtcw_tester_sway(const RtcwGameRules& r, const gc::RtcwPlayerState& ps) {
  if (!rtcw_tester_scoped(ps.weapon) || rtcw_tester_worn(r, ps.weapon) != nullptr) return {};
  return gc::rtcw_sp_sway({}, ps.aim_spread, r.game.level_time);
}

int32_t rtcw_tester_gun(const gc::RtcwPlayerState& ps, const RtcwTesterFoe& foe) {
  // With nobody about he takes out the big ones to load them: it takes too long before a giant.
  if (foe.slot < 0)
    for (const int32_t gun : {gc::kRtcwWeaponVenom, gc::kRtcwWeaponPanzerfaust})
      if (wants_loading(ps, gun)) return gun;
  const bool big = !foe.hot && loaded(ps, gc::kRtcwWeaponVenom);
  const bool rocket = ps.weapon == gc::kRtcwWeaponPanzerfaust;
  // One rocket from far off, if it is in the tube; else rockets only when the big gun is empty:
  // before a giant it takes too long to load, and to change between the two.
  const bool ready = ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gc::kRtcwWeaponPanzerfaust))] > 0;
  if (foe.stands >= kGiant && foe.open && loaded(ps, gc::kRtcwWeaponPanzerfaust) &&
      foe.away > (big      ? kFirstFrom
                  : rocket ? kBlastStill
                           : kBlast) &&
      (ready || !big))
    return gc::kRtcwWeaponPanzerfaust;
  if (foe.stands >= kStout && foe.away < kTeslaReach && loaded(ps, gc::kRtcwWeaponTesla))
    return gc::kRtcwWeaponTesla;
  if (foe.stands >= kStout && foe.away < (foe.brawls || foe.stands >= kGiant ? kComesFrom : kFar) &&
      big)
    return gc::kRtcwWeaponVenom;
  const bool far_out = rtcw_tester_scoped(ps.weapon) || ps.weapon == gc::kRtcwWeaponMauser;
  const std::span<const int32_t> guns =
      foe.away > (far_out ? kFarStill : kFar) ? std::span<const int32_t>(kFarGuns) : kNearGuns;
  // One that runs at him leaves no time for a scope.
  for (const int32_t gun : guns)
    if (loaded(ps, gun) && !(foe.brawls && rtcw_tester_scoped(gun))) return gun;
  return gc::kRtcwWeaponKnife;
}

void rtcw_tester_arsenal(const gc::RtcwPlayerState& ps, int32_t chosen,
                         std::vector<sb::SoloGun>& out) {
  out.clear();
  if (has(ps, gc::kRtcwWeaponKnife))
    out.push_back({&row_of(gc::kRtcwWeaponKnife, Listed::kCarried), 1});
  const auto add = [&](int32_t gun) {
    if (!has(ps, gun)) return;
    const int32_t clip = gc::rtcw_sp_weapon(gun).clip_most;
    sb::SoloGun g{&row_of(gun, gun == chosen ? Listed::kChosen : Listed::kCarried),
                  float(rounds(ps, gun))};
    if (clip > 0) {
      g.in_it = float(ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))]);
      g.magazine = float(clip);
    }
    out.push_back(g);
  };
  for (const int32_t gun : kFarGuns) add(gun);
  add(gc::kRtcwWeaponTesla);
  add(gc::kRtcwWeaponPanzerfaust);
}

const gc::RtcwWornArm* rtcw_tester_worn(const RtcwGameRules& r, int32_t weapon) {
  return gc::rtcw_worn_arm(gc::rtcw_worn(r.set.wear, r.set.release), weapon);
}

int32_t rtcw_tester_worn_gun(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe) {
  constexpr float kNobodyNear = 400;
  const gc::RtcwWorn* worn = gc::rtcw_worn(r.set.wear, r.set.release);
  if (worn == nullptr) return 0;
  return gc::rtcw_worn_best(*worn, gc::RtcwRelease::kSingle, r.game.clients[size_t(slot)],
                            foe.slot < 0 ? kNobodyNear : foe.away);
}

void rtcw_tester_worn_arsenal(const RtcwGameRules& r, int32_t slot, int32_t chosen,
                              std::vector<sb::SoloGun>& out) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  out.clear();
  for (int32_t gun = 1; gun < gc::kRtcwWeaponMonsterAttack1; ++gun) {
    const gc::RtcwWornArm* arm = rtcw_tester_worn(r, gun);
    if (!has(ps, gun) || arm == nullptr) continue;
    const float shots =
        arm->cost > 0
            ? float(gc::rtcw_worn_rounds(ps, gun, gc::RtcwRelease::kSingle)) / float(arm->cost)
            : 1;
    out.push_back({&row_of(gun, gun == chosen ? Listed::kWorn : Listed::kCarried), shots});
  }
}

sh::Vec3f rtcw_tester_worn_lead(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                                sh::Vec3f view) {
  constexpr float kMostLead = 25;  // degrees; more is another one he looks at
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const gc::RtcwWornArm* arm = rtcw_tester_worn(r, ps.weapon);
  if (arm == nullptr || foe.slot < 0 || !foe.shows) return {};
  const float(&v)[3] = r.game.clients[size_t(foe.slot)].velocity;
  const sh::Vec3f eye = rtcw_tester_eye(ps);
  const sh::Vec3f to = ge::gen3::to_angles(
      gc::rtcw_worn_aim(*arm, eye, rtcw_tester_chest(r, foe.slot), {v[0], v[1], v[2]}) - eye);
  const sh::Vec3f lead{ge::gen3::angle_apart(to.x, view.x), ge::gen3::angle_apart(to.y, view.y), 0};
  return std::max(std::fabs(lead.x), std::fabs(lead.y)) > kMostLead ? sh::Vec3f{} : lead;
}

bool rtcw_tester_worn_shoots(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                             sh::Vec3f view) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const gc::RtcwWornArm* arm = rtcw_tester_worn(r, ps.weapon);
  if (arm == nullptr) return false;
  if (foe.shows && !gc::rtcw_worn_reaches(*arm, foe.away)) return false;
  if (arm->charge.blast <= 0) return true;
  const sh::Vec3f eye = rtcw_tester_eye(ps);
  const RtcwTrace near = ge::gen3::space_trace(
      r.space, r.game.ents.data(), eye, {}, {},
      eye + sh::angle_vectors(view).forward * arm->charge.reach, slot, gc::rtcw_mask_shot(true));
  return near.fraction == 1;
}

bool rtcw_tester_strays(const gc::RtcwPlayerState& ps, const RtcwTesterFoe& foe) {
  const gc::RtcwGun* gun = gc::rtcw_sp_gun(ps.weapon);
  if (gun == nullptr || foe.away < kClose || ps.aim_spread < kSteady) return false;
  const float strays =
      float(gun->stray) * gc::rtcw_sp_shake(ps.weapon, ps.aim_spread) * foe.away / kStrayAt;
  return strays >= (foe.head ? kHeadWide : kWide) * (gun->scoped ? kScopeDares : 1);
}

float rtcw_tester_room(const RtcwGameRules& r, int32_t slot, sh::Vec3f way) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f lo{ps.mins[0], ps.mins[1], ps.mins[2] + 18},
      hi{ps.maxs[0], ps.maxs[1], ps.maxs[2]};
  const sh::Vec3f here = place(r, slot);
  const RtcwTrace out = ge::gen3::space_trace(r.space, r.game.ents.data(), here, lo, hi,
                                              here + way * kRunOut, slot, gc::kRtcwMaskPlayerSolid);
  const RtcwTrace down =
      ge::gen3::space_trace(r.space, r.game.ents.data(), out.end, lo, hi,
                            out.end - sh::Vec3f{0, 0, kLow}, slot, gc::kRtcwMaskPlayerSolid);
  return down.fraction < 1 ? out.fraction * kRunOut : 0;
}

sh::Vec3f rtcw_tester_dodges(const RtcwGameRules& r, int32_t slot) {
  const float(&o)[3] = r.game.clients[size_t(slot)].origin;
  const sh::Vec3f here{o[0], o[1], o[2]};
  sh::Vec3f way;
  float soonest = kDodgeWithin;
  for (const RtcwMissileInAir& m : r.missiles) {
    if (m.charge == nullptr || m.burst_at >= 0 || m.shooter == slot) continue;
    const RtcwEnt& it = r.game.ents[size_t(m.entity)];
    sh::Vec3f off = here - it.r.origin;
    if (m.charge->thrown) {
      // It lands about there: straight away from it.
      if (sh::length(off) > m.load.reach + kDodgeClear) continue;
      off.z = 0;
      if (sh::normalize(off) == 0) off = {1, 0, 0};
      if (soonest == kDodgeWithin) way = off;
      continue;
    }
    sh::Vec3f path{it.s.pos.delta[0], it.s.pos.delta[1], it.s.pos.delta[2]};
    const float speed = sh::normalize(path);
    if (speed == 0) continue;
    const float along = sh::dot(off, path), in = along / speed;
    if (along <= 0 || in >= soonest) continue;
    const sh::Vec3f miss = off - path * along;
    if (sh::length(miss) > kDodgeClear) continue;
    soonest = in;
    const sh::Vec3f right{path.y, -path.x, 0};
    way = right * (sh::dot(miss, right) >= 0 ? 1.0f : -1.0f);
    sh::normalize(way);
  }
  return way;
}

}  // namespace shooters_edge::server
