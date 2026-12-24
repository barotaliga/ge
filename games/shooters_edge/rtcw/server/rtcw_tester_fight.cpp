// The tester's fighting (rtcw_tester_fight.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester's fighting: lines of sight, guns by distance
// ge:keywords rtcw tester fight enemy head-shot aim stray gun-by-distance mounted-gun line-of-sight
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_fight.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_choice.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_mounted.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace shooters_edge::server {
namespace {

constexpr float kSees = 3000, kKnifeReach = 40;
constexpr float kFar = 500, kFarStill = 350;  // where the far guns come out, and go away again
constexpr float kHears = 500;                 // how near a tough one is for him to be ready for it
constexpr float kNotNoticed = 900, kUponHim = 160;  // whom a quiet man fights: within these
constexpr float kAtGun = 0.35f, kFought = 0.8f;
constexpr float kCrouchedLift = 8, kChest = 0.4f, kInside = 4;
constexpr float kWide = 16, kHeadWide = 7;  // the half width of a body, and of a head and a little
constexpr float kClose = 300;               // nearer than this he does not wait for his aim
constexpr float kScopeDares = 1.5f;         // times that: a scope takes too long to settle for less
constexpr int32_t kSteady = 12;             // an aim spread as good as settled
constexpr float kHideWithin = 1.64f;        // seconds of way to a place out of sight
constexpr float kDodgeWithin = 1.2f, kDodgeClear = 100;  // seconds, and units past him
constexpr float kThere = 6;
constexpr int32_t kHurt = 35, kHideMs = 2500, kHideReloadMs = 5000, kHideAgainMs = 6000;
constexpr int32_t kHosedMs = 300, kHosedAgainMs = 1000;  // hit that lately; and a look out at it
constexpr float kStrayAt = 8192;                         // the range a gun's stray is given at
constexpr int32_t kStout = 160, kGiant = 600;            // over a guard, a walking corpse
constexpr float kBlast = 240, kBlastStill = 215;         // where a rocket does him no harm
constexpr float kArms = 180;                             // how near hands are a danger,
constexpr float kShocks = 280;                           // and one that shocks all about it
constexpr float kComesFrom = 1200;                       // from where it is soon upon him
constexpr float kStepsOff = 24;                          // a step worth taking
constexpr float kRunOut = 72, kLow = 72;  // how far a step carries him, and a drop he takes
constexpr int kWaysOff = 16;

constexpr std::array<int32_t, 9> kNearGuns = {
    gc::kRtcwWeaponThompson, gc::kRtcwWeaponMp40,   gc::kRtcwWeaponSten,
    gc::kRtcwWeaponFg42,     gc::kRtcwWeaponVenom,  gc::kRtcwWeaponColt,
    gc::kRtcwWeaponLuger,    gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand};
constexpr float kTeslaReach = 600;
constexpr int32_t kFewRounds = 3;  // he looks for more under this part of what he can carry
constexpr std::array<int32_t, 11> kFarGuns = {
    gc::kRtcwWeaponFg42scope, gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponFg42,
    gc::kRtcwWeaponMauser,    gc::kRtcwWeaponGarand,      gc::kRtcwWeaponMp40,
    gc::kRtcwWeaponColt,      gc::kRtcwWeaponThompson,    gc::kRtcwWeaponLuger,
    gc::kRtcwWeaponSten,      gc::kRtcwWeaponVenom};

// Those nobody hears.
constexpr std::array<int32_t, 2> kSoftGuns = {gc::kRtcwWeaponSten, gc::kRtcwWeaponSilencer};
constexpr std::array<int32_t, 5> kSoftFarGuns = {gc::kRtcwWeaponSnooperscope,
                                                 gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponMauser,
                                                 gc::kRtcwWeaponGarand, gc::kRtcwWeaponFg42};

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

// Whether it shocks all about it.
bool shocks(const RtcwGameRules& r, int32_t who) {
  return rtcw_cast_holds(r.game.clients[size_t(who)], gc::kRtcwWeaponMonsterAttack3);
}
// Whether it fights with its own hands.
bool brawls(const RtcwGameRules& r, int32_t who) {
  return shocks(r, who) ||
         rtcw_cast_holds(r.game.clients[size_t(who)], gc::kRtcwWeaponMonsterAttack1);
}

// Whether one of them is after him with a gun that takes its time to come up to speed.
bool hosed(const RtcwGameRules& r, int32_t slot) {
  for (int32_t i = 0; i < kRtcwGameClients; ++i)
    if (i != slot && enemy(r, i) && r.game.clients[size_t(i)].weapon == gc::kRtcwWeaponVenom &&
        r.campaign.moods[size_t(i)].enemy == slot &&
        sh::length(place(r, i) - place(r, slot)) < kSees)
      return true;
  return false;
}

// How near to it he had better not be.
float arms(const RtcwGameRules& r, int32_t who) { return shocks(r, who) ? kShocks : kArms; }

// Those that strike with their hands, or shock, near enough for it.
std::vector<sh::Vec3f> upon_him(const RtcwGameRules& r, int32_t slot) {
  std::vector<sh::Vec3f> near;
  for (int32_t i = 0; i < kRtcwGameClients; ++i)
    if (i != slot && enemy(r, i) && brawls(r, i) &&
        sh::length(place(r, i) - place(r, slot)) < arms(r, i))
      near.push_back(place(r, i));
  return near;
}

// Whether a worn weapon fired along `view` does its work on the enemy, and none on him.
bool worn_shoots(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe, sh::Vec3f view,
                 const gc::RtcwWornArm& arm) {
  constexpr float kOfBlast = 0.4f, kDegrees = 57.3f;
  if (!gc::rtcw_worn_reaches(arm, foe.away)) return false;
  const sh::Vec3f want = rtcw_tester_worn_view(r, slot, foe, arm);
  const float off = std::max(std::abs(ge::gen3::angle_apart(want.x, view.x)),
                             std::abs(ge::gen3::angle_apart(want.y, view.y)));
  const float blast = arm.charge.blast > 0 ? arm.charge.reach : 0;
  if (off > kDegrees * (kWide + blast * kOfBlast) / std::max(foe.away, kWide)) return false;
  if (blast == 0) return true;
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  const RtcwTrace near = ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {},
                                               eye + sh::angle_vectors(view).forward * blast, slot,
                                               gc::rtcw_mask_shot(true));
  return near.fraction == 1;
}

}  // namespace

sh::Vec3f rtcw_tester_eye(const gc::RtcwPlayerState& ps) {
  return {ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
}

RtcwTesterFoe rtcw_tester_foe(const RtcwGameRules& r, int32_t slot, int32_t before,
                              RtcwTesterManner manner, int32_t heeds, int32_t spared) {
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  RtcwTesterFoe best;
  float least = kSees;
  for (int32_t i = 0; i < kRtcwGameClients; ++i) {
    if (i == slot || i == spared || !enemy(r, i)) continue;
    const float away = sh::length(chest(r, i) - eye);
    if ((manner == RtcwTesterManner::kQuiet || manner == RtcwTesterManner::kWaits) && i != heeds) {
      const bool knows = r.campaign.moods[size_t(i)].enemy == slot;
      const bool minds = knows && manner == RtcwTesterManner::kQuiet;
      if (away > (minds ? kNotNoticed : kUponHim)) continue;
    }
    float counts = away;
    if (r.game.clients[size_t(i)].persistant[kRtcwKeptMountedGun] != 0) counts *= kAtGun;
    if (i == before) counts *= kFought;
    if (away >= kSees || counts >= least) continue;
    const sh::Vec3f up = head(r, i), mid = chest(r, i);
    bool head_shows = clear(r, slot, eye, up, i);
    const bool chest_shows = clear(r, slot, eye, mid, i);
    if (!head_shows && !chest_shows) continue;
    // One round from a scoped gun is enough wherever it meets him: the easier mark.
    if (chest_shows && rtcw_tester_scoped(r.game.clients[size_t(slot)].weapon)) head_shows = false;
    least = counts;
    best = {.slot = i, .head = head_shows, .aim = head_shows ? up : mid, .away = away};
  }
  if (best.slot >= 0) {
    best.stands = r.game.clients[size_t(best.slot)].stats[gc::kRtcwStatMaxHealth];
    best.brawls = brawls(r, best.slot);
  }
  return best;
}

sh::Vec3f rtcw_tester_backs(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe) {
  const std::vector<sh::Vec3f> near = upon_him(r, slot);
  const sh::Vec3f here = place(r, slot);
  sh::Vec3f best;
  if (near.empty()) return best;
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  const auto nearest = [&](sh::Vec3f at) {
    float least = kShocks * 2;
    for (const sh::Vec3f& n : near) least = std::min(least, sh::length(n - at));
    return least;
  };
  float most = nearest(here);
  for (int turn = 0; turn < kWaysOff; ++turn) {
    const sh::Vec3f way = sh::angle_vectors({0, float(turn) * (360.0f / kWaysOff), 0}).forward;
    const float room = rtcw_tester_room(r, slot, way);
    if (room < kStepsOff) continue;
    const float clear_of = nearest(here + way * room);
    if (clear_of <= most || !clear(r, slot, eye + way * kStepsOff, foe.aim, foe.slot)) continue;
    most = clear_of;
    best = way;
  }
  return best;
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

int32_t rtcw_tester_expects(const RtcwGameRules& r, int32_t slot) {
  int32_t most = 0;
  for (int32_t i = 0; i < kRtcwGameClients; ++i) {
    if (i == slot || !enemy(r, i) || r.campaign.moods[size_t(i)].enemy != slot) continue;
    if (sh::length(chest(r, i) - chest(r, slot)) > kHears) continue;
    most = std::max(most, r.game.clients[size_t(i)].stats[gc::kRtcwStatMaxHealth]);
  }
  return most;
}

const gc::RtcwWornArm* rtcw_tester_worn(const RtcwGameRules& r, int32_t weapon) {
  return gc::rtcw_worn_arm(gc::rtcw_worn(r.set.wear, r.set.release), weapon);
}

sh::Vec3f rtcw_tester_worn_view(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                                const gc::RtcwWornArm& arm) {
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  const float(&v)[3] = r.game.clients[size_t(foe.slot)].velocity;
  return ge::gen3::to_angles(gc::rtcw_worn_aim(arm, eye, foe.aim, {v[0], v[1], v[2]}) - eye);
}

bool rtcw_tester_worn_short(const RtcwGameRules& r, int32_t slot, int32_t row) {
  const gc::RtcwWorn* worn = gc::rtcw_worn(r.set.wear, r.set.release);
  const gc::RtcwWornItem* item = gc::rtcw_worn_item(worn, row);
  if (item == nullptr || item->most == 0) return false;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t of = gc::rtcw_sp_ammo_slot(gc::rtcw_sp_items()[size_t(row)].tag);
  for (int32_t gun = 1; gun < gc::kRtcwWeaponCount; ++gun)
    if (has(ps, gun) && gc::rtcw_sp_ammo_slot(gun) == of && rtcw_tester_worn(r, gun) != nullptr &&
        gc::rtcw_worn_rounds(ps, gun, gc::RtcwRelease::kSingle) < item->most / kFewRounds)
      return true;
  return false;
}

sh::Vec3f rtcw_tester_sway(const RtcwGameRules& r, const gc::RtcwPlayerState& ps) {
  if (!rtcw_tester_scoped(ps.weapon) || rtcw_tester_worn(r, ps.weapon) != nullptr) return {};
  return gc::rtcw_sp_sway({}, ps.aim_spread, r.game.level_time);
}

int32_t rtcw_tester_gun(const gc::RtcwPlayerState& ps, float away, RtcwTesterManner manner,
                        int32_t stands, bool still, bool comes) {
  const bool rocket = ps.weapon == gc::kRtcwWeaponPanzerfaust;
  if (stands >= kGiant && away > (rocket ? kBlastStill : kBlast) &&
      loaded(ps, gc::kRtcwWeaponPanzerfaust))
    return gc::kRtcwWeaponPanzerfaust;
  if (stands >= kStout && away < kTeslaReach && loaded(ps, gc::kRtcwWeaponTesla))
    return gc::kRtcwWeaponTesla;
  if (stands >= kStout && away < (comes ? kComesFrom : kFar) && loaded(ps, gc::kRtcwWeaponVenom))
    return gc::kRtcwWeaponVenom;
  const bool far_out = rtcw_tester_scoped(ps.weapon) || ps.weapon == gc::kRtcwWeaponMauser;
  const std::span<const int32_t> guns =
      away > (far_out ? kFarStill : kFar) ? std::span<const int32_t>(kFarGuns) : kNearGuns;
  std::span<const int32_t> first;
  if (manner == RtcwTesterManner::kQuiet) first = kSoftGuns;
  if (manner == RtcwTesterManner::kWaits ||
      (manner == RtcwTesterManner::kQuiet && away > (far_out ? kFarStill : kFar)))
    first = kSoftFarGuns;
  for (const std::span<const int32_t> some : {first, guns})
    for (const int32_t gun : some)
      if (loaded(ps, gun) && (still || !rtcw_tester_scoped(gun))) return gun;
  return gc::kRtcwWeaponKnife;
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
  if (const gc::RtcwWornArm* arm = rtcw_tester_worn(r, ps.weapon); arm != nullptr)
    return worn_shoots(r, slot, foe, view, *arm);
  const bool knife = ps.weapon == gc::kRtcwWeaponKnife;
  const sh::Vec3f eye = rtcw_tester_eye(ps),
                  along = sh::angle_vectors(view + rtcw_tester_sway(r, ps)).forward;
  const RtcwTrace shot = ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {},
                                               eye + along * (knife ? kKnifeReach : kSees * 2),
                                               slot, gc::rtcw_mask_shot(true));
  if (shot.entity != foe.slot) return false;
  const gc::RtcwGun* gun = gc::rtcw_sp_gun(ps.weapon);
  if (knife || gun == nullptr || foe.away < kClose || ps.aim_spread < kSteady) return true;
  const float strays =
      float(gun->stray) * gc::rtcw_sp_shake(ps.weapon, ps.aim_spread) * foe.away / kStrayAt;
  return strays < (foe.head ? kHeadWide : kWide) * (gun->scoped ? kScopeDares : 1);
}

int32_t rtcw_tester_charge(const RtcwGameRules& r, int32_t slot, sh::Vec3f& at, int32_t spared,
                           int32_t kept) {
  const sh::Vec3f eye = rtcw_tester_eye(r.game.clients[size_t(slot)]);
  float nearest = kSees;
  int32_t found = -1;
  const auto look = [&](int32_t entity) {
    const RtcwSpEntity& e = r.game.sp[size_t(entity)];
    if (entity == spared || e.target.empty()) return;
    const bool walled = std::any_of(r.breaks.all.begin(), r.breaks.all.end(), [&](const auto& b) {
      return b.state == RtcwBreakState::kWhole && b.tough &&
             r.game.sp[size_t(b.entity)].target_name == e.target;
    });
    // A bar across a door: once broken, the door is no longer locked.
    const bool barred = std::ranges::any_of(r.game.sp, [&](const RtcwSpEntity& lock) {
      return lock.class_name == "target_lock" && lock.target_name == e.target;
    });
    if (!walled && !barred) return;
    const auto& box = r.game.ents[size_t(entity)].r;
    const sh::Vec3f middle = (box.absmin + box.absmax) * 0.5f;
    const float away = entity == kept ? -1 : sh::length(middle - eye);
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

bool rtcw_tester_spins(const RtcwGameRules& r, int32_t slot, int32_t who) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (who < 0 || ps.weapon != gc::kRtcwWeaponVenom) return false;
  if (rtcw_tester_worn(r, ps.weapon) != nullptr) return false;  // it is at speed at once
  const gc::RtcwPlayerState& his = r.game.clients[size_t(who)];
  const sh::Vec3f to{his.origin[0] - ps.origin[0], his.origin[1] - ps.origin[1],
                     his.origin[2] - ps.origin[2]};
  return his.stats[gc::kRtcwStatMaxHealth] >= kStout && his.stats[gc::kRtcwStatHealth] > 0 &&
         sh::length(to) < (brawls(r, who) ? kComesFrom : kFar);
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

bool rtcw_tester_short_of(const gc::RtcwPlayerState& ps, int32_t weapon) {
  // He throws nothing.
  if (const gc::RtcwCharge* c = gc::rtcw_sp_charge(weapon); c != nullptr && c->thrown) return false;
  const int32_t of = gc::rtcw_sp_ammo_slot(weapon);
  const int32_t few = gc::rtcw_sp_weapon(weapon).ammo_most / kFewRounds;
  return std::ranges::any_of(kFarGuns, [&](int32_t gun) {
    return has(ps, gun) && gc::rtcw_sp_ammo_slot(gun) == of && rounds(ps, gun) < few;
  });
}

bool rtcw_tester_spent(const gc::RtcwPlayerState& ps) {
  for (const int32_t gun : kNearGuns)
    if (has(ps, gun) && rounds(ps, gun) >= gc::rtcw_sp_weapon(gun).clip_most) return false;
  return true;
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
  const bool empty = rtcw_tester_empty(ps) && rtcw_tester_worn(r, ps.weapon) == nullptr;
  const int32_t health = ps.stats[gc::kRtcwStatHealth];
  if (t.hides) {
    // There, and seen all the same: they came after him.
    const float(&o)[3] = ps.origin;
    const bool there =
        sh::length(sh::Vec3f{o[0], o[1], 0} - sh::Vec3f{t.hide_at.x, t.hide_at.y, 0}) < kThere;
    const bool found = there && t.enemy >= 0 && !empty;
    if (now < t.hide_until && !found && upon_him(r, slot).empty()) return true;
    t.hides = false;
    t.hide_again_at = now + (hosed(r, slot) ? kHosedAgainMs : kHideAgainMs);
    return false;
  }
  // One whose big gun has come up to speed hits him with nearly all of it: out of its sight it runs
  // down again.
  const bool pinned = now - t.hit_at < kHosedMs && hosed(r, slot);
  if (t.enemy < 0 || now < t.hide_again_at || !(empty || pinned || health < kHurt)) return false;
  if (!upon_him(r, slot).empty()) return false;  // they come after him: he keeps away from them
  const std::vector<sh::Vec3f> eyes = rtcw_tester_watchers(r, slot);
  const sb::Way way = rtcw_way_cover(r, t.ways, slot, eyes, kHideWithin);
  t.hide_again_at = now + 1000;
  if (!way.found) return false;
  t.hides = true;
  t.hide_at = way.steps.back().at;
  t.hide_until = now + (empty ? kHideReloadMs : kHideMs);
  return true;
}

}  // namespace shooters_edge::server
