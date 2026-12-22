// The tester's fighting (rtcw_tester_fight.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester's fighting: lines of sight, guns by distance
// ge:keywords rtcw tester fight enemy head-shot aim stray gun-by-distance mounted-gun line-of-sight
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_fight.hpp"

#include <algorithm>
#include <array>
#include <span>

#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_mounted.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace shooters_edge::server {
namespace {

constexpr float kSees = 3000, kKnifeReach = 40;
constexpr float kFar = 500, kFarStill = 350;  // where the far guns come out, and go away again
constexpr float kAtGun = 0.35f, kFought = 0.8f;
constexpr float kCrouchedLift = 8, kChest = 0.4f, kInside = 4;
constexpr float kWide = 16, kHeadWide = 7;  // the half width of a body, and of a head and a little
constexpr float kClose = 300;               // nearer than this he does not wait for his aim
constexpr int32_t kSteady = 12;             // an aim spread as good as settled
constexpr float kHideWithin = 420;          // units of way to a place out of sight
constexpr float kDodgeWithin = 1.2f, kDodgeClear = 100;  // seconds, and units past him
constexpr float kThere = 20;
constexpr int32_t kHurt = 35, kHideMs = 2500, kHideReloadMs = 5000, kHideAgainMs = 6000;
constexpr int32_t kScopeSteady = 25;  // and one a scope hardly sways at
constexpr float kStrayAt = 8192;      // the range a gun's stray is given at

constexpr std::array<int32_t, 9> kNearGuns = {
    gc::kRtcwWeaponThompson, gc::kRtcwWeaponMp40,   gc::kRtcwWeaponSten,
    gc::kRtcwWeaponFg42,     gc::kRtcwWeaponVenom,  gc::kRtcwWeaponColt,
    gc::kRtcwWeaponLuger,    gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand};
// Against one who takes a clip and more.
constexpr std::array<int32_t, 2> kHeavyGuns = {gc::kRtcwWeaponTesla, gc::kRtcwWeaponVenom};
constexpr int32_t kTough = 150, kToughStill = 40;  // of health: they come out, and go away again
constexpr float kTeslaReach = 600;
constexpr int32_t kFewRounds = 3;  // he looks for more under this part of what he can carry
constexpr float kRocketNear = 350, kRocketFar = 1500;  // clear of its own blast, and slow to come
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

sh::Vec3f place(const RtcwGameRules& r, int32_t who) { return r.game.ents[size_t(who)].r.origin; }
sh::Vec3f head(const RtcwGameRules& r, int32_t who) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(who)];
  const bool down = (ps.move_flags & gc::kRtcwFlagDucked) != 0;
  const float up = down ? ps.crouch_view_height + kCrouchedLift : float(ps.view_height);
  // A beast on all fours looks out from over its own body: a shot at its eyes would pass above it.
  return place(r, who) + sh::Vec3f{0, 0, std::min(up, r.game.ents[size_t(who)].r.maxs.z - kInside)};
}
sh::Vec3f chest(const RtcwGameRules& r, int32_t who) {
  return place(r, who) + sh::Vec3f{0, 0, r.game.ents[size_t(who)].r.maxs.z * kChest};
}

// A shot from `from` to `to` meets the body `who`, or nothing at all.
bool clear(const RtcwGameRules& r, int32_t slot, sh::Vec3f from, sh::Vec3f to, int32_t who) {
  const RtcwTrace t = ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, slot,
                                            gc::rtcw_mask_shot(true));
  return t.fraction == 1 || t.entity == who;
}

bool enemy(const RtcwGameRules& r, int32_t who) {
  const RtcwCampaign& c = r.campaign;
  const int32_t cast = c.cast_in[size_t(who)];
  if (cast < 0 || !r.game.ents[size_t(who)].r.linked) return false;
  const int32_t team = c.casts[size_t(cast)].setup.team;
  return team != int32_t(gc::RtcwCastTeam::kAllies) &&
         team != int32_t(gc::RtcwCastTeam::kNeutral) &&
         r.game.clients[size_t(who)].stats[gc::kRtcwStatHealth] > 0;
}

}  // namespace

sh::Vec3f rtcw_tester_eye(const gc::RtcwPlayerState& ps) {
  return {ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
}

RtcwTesterFoe rtcw_tester_foe(const RtcwGameRules& r, int32_t slot, int32_t before) {
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  RtcwTesterFoe best;
  float least = kSees;
  for (int32_t i = 0; i < kRtcwGameClients; ++i) {
    if (i == slot || !enemy(r, i)) continue;
    const float away = sh::length(chest(r, i) - eye);
    float counts = away;
    if (r.game.clients[size_t(i)].persistant[kRtcwKeptMountedGun] != 0) counts *= kAtGun;
    if (i == before) counts *= kFought;
    if (away >= kSees || counts >= least) continue;
    const sh::Vec3f up = head(r, i), mid = chest(r, i);
    const bool head_shows = clear(r, slot, eye, up, i);
    if (!head_shows && !clear(r, slot, eye, mid, i)) continue;
    least = counts;
    best = {.slot = i, .head = head_shows, .aim = head_shows ? up : mid, .away = away};
  }
  return best;
}

std::vector<sh::Vec3f> rtcw_tester_watchers(const RtcwGameRules& r, int32_t slot) {
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  std::vector<sh::Vec3f> eyes;
  for (int32_t i = 0; i < kRtcwGameClients; ++i)
    if (i != slot && enemy(r, i) && sh::length(head(r, i) - eye) < kSees &&
        clear(r, slot, eye, head(r, i), i))
      eyes.push_back(head(r, i));
  return eyes;
}

bool rtcw_tester_scoped(int32_t weapon) {
  const gc::RtcwGun* gun = gc::rtcw_sp_gun(weapon);
  return gun != nullptr && gun->scoped;
}

int32_t rtcw_tester_gun(const gc::RtcwPlayerState& ps, float away, int32_t health) {
  const bool heavy = std::ranges::find(kHeavyGuns, ps.weapon) != kHeavyGuns.end();
  if (health > (heavy ? kToughStill : kTough)) {
    if (health > kTough && away > kRocketNear && away < kRocketFar &&
        loaded(ps, gc::kRtcwWeaponPanzerfaust))
      return gc::kRtcwWeaponPanzerfaust;
    for (const int32_t gun : kHeavyGuns)
      if (loaded(ps, gun) && (gun != gc::kRtcwWeaponTesla || away < kTeslaReach)) return gun;
  }
  const bool far_out = rtcw_tester_scoped(ps.weapon) || ps.weapon == gc::kRtcwWeaponMauser;
  const std::span<const int32_t> guns =
      away > (far_out ? kFarStill : kFar) ? std::span<const int32_t>(kFarGuns) : kNearGuns;
  for (const int32_t gun : guns)
    if (loaded(ps, gun)) return gun;
  return gc::kRtcwWeaponKnife;
}

bool rtcw_tester_runs_low(const gc::RtcwPlayerState& ps, int32_t weapon) {
  const int32_t rounds = gc::rtcw_sp_ammo_slot(weapon);
  const int32_t few = gc::rtcw_sp_weapon(weapon).ammo_most / kFewRounds;
  const auto empties = [&](int32_t gun) {
    return has(ps, gun) && gc::rtcw_sp_ammo_slot(gun) == rounds &&
           ps.ammo[size_t(rounds)] + ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))] < few;
  };
  return std::ranges::any_of(kFarGuns, empties) || std::ranges::any_of(kHeavyGuns, empties);
}

bool rtcw_tester_clear(const RtcwGameRules& r, int32_t slot, sh::Vec3f at, int32_t entity) {
  return clear(r, slot, rtcw_tester_eye(r.game.clients[size_t(slot)]), at, entity);
}

bool rtcw_tester_low_enough(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f eye{ps.origin[0], ps.origin[1], ps.origin[2] + ps.crouch_view_height};
  return clear(r, slot, eye, foe.aim, foe.slot);
}

bool rtcw_tester_shoots(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                        sh::Vec3f view) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const bool knife = ps.weapon == gc::kRtcwWeaponKnife;
  const sh::Vec3f eye = rtcw_tester_eye(ps), along = sh::angle_vectors(view).forward;
  const RtcwTrace shot = ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {},
                                               eye + along * (knife ? kKnifeReach : kSees * 2),
                                               slot, gc::rtcw_mask_shot(true));
  if (shot.entity != foe.slot) return false;
  const gc::RtcwGun* gun = gc::rtcw_sp_gun(ps.weapon);
  if (gun != nullptr && gun->scoped) return ps.aim_spread < kScopeSteady;
  if (knife || gun == nullptr || foe.away < kClose || ps.aim_spread < kSteady) return true;
  const float strays =
      float(gun->stray) * gc::rtcw_sp_shake(ps.weapon, ps.aim_spread) * foe.away / kStrayAt;
  return strays < (foe.head ? kHeadWide : kWide);
}

int32_t rtcw_tester_charge(const RtcwGameRules& r, int32_t slot, sh::Vec3f& at) {
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  float nearest = kSees;
  int32_t found = -1;
  const auto look = [&](int32_t entity) {
    const RtcwSpEntity& e = r.game.sp[size_t(entity)];
    if (e.target.empty()) return;
    const bool walled = std::any_of(r.breaks.all.begin(), r.breaks.all.end(), [&](const auto& b) {
      return b.state == RtcwBreakState::kWhole && b.tough &&
             r.game.sp[size_t(b.entity)].target_name == e.target;
    });
    if (!walled) return;
    const auto& box = r.game.ents[size_t(entity)].r;
    const sh::Vec3f middle = (box.absmin + box.absmax) * 0.5f;
    const float away = sh::length(middle - eye);
    if (away >= nearest) return;
    nearest = away;
    found = entity;
    at = middle;
  };
  for (const RtcwFurniture& f : r.furnishings.all)
    if (f.barrel && f.state == RtcwFurnitureState::kStands) look(f.entity);
  for (const RtcwBreakable& b : r.breaks.all)
    if (b.state == RtcwBreakState::kWhole && !b.tough && b.by == RtcwBreakBy::kAnything)
      look(b.entity);
  return found;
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

bool rtcw_tester_reloads(const gc::RtcwPlayerState& ps) {
  const int32_t clip = ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(ps.weapon))];
  return ps.weapon != gc::kRtcwWeaponKnife && clip < gc::rtcw_sp_weapon(ps.weapon).clip_most &&
         ps.ammo[size_t(gc::rtcw_sp_ammo_slot(ps.weapon))] > 0;
}

bool rtcw_tester_empty(const gc::RtcwPlayerState& ps) {
  return rtcw_tester_reloads(ps) && ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(ps.weapon))] == 0;
}

bool rtcw_tester_low(const gc::RtcwPlayerState& ps) {
  return ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(ps.weapon))] * 2 <
         gc::rtcw_sp_weapon(ps.weapon).clip_most;
}

bool rtcw_tester_hides(const RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t now = r.game.level_time;
  const bool empty = rtcw_tester_empty(ps);
  if (t.hides) {
    // There, and seen all the same: they came after him.
    const float(&o)[3] = ps.origin;
    const bool there =
        sh::length(sh::Vec3f{o[0], o[1], 0} - sh::Vec3f{t.hide_at.x, t.hide_at.y, 0}) < kThere;
    if (now < t.hide_until && !(there && t.enemy >= 0 && !empty)) return true;
    t.hides = false;
    t.hide_again_at = now + kHideAgainMs;
    return false;
  }
  if (t.enemy < 0 || now < t.hide_again_at || !(empty || ps.stats[gc::kRtcwStatHealth] < kHurt))
    return false;
  const std::vector<sh::Vec3f> eyes = rtcw_tester_watchers(r, slot);
  const std::vector<RtcwWayPoint> way = rtcw_way_cover(r, t.ways, slot, eyes, kHideWithin);
  t.hide_again_at = now + 1000;
  if (way.empty()) return false;
  t.hides = true;
  t.hide_at = way.back().at;
  t.hide_until = now + (empty ? kHideReloadMs : kHideMs);
  return true;
}

}  // namespace shooters_edge::server
