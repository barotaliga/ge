// The tester's fighting (rtcw_tester_fight.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester's fighting: lines of sight, guns by distance
// ge:keywords rtcw tester fight enemy head-shot aim stray gun-by-distance mounted-gun line-of-sight
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_fight.hpp"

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
constexpr float kFar = 800, kFarStill = 550;  // where the far guns come out, and go away again
constexpr float kAtGun = 0.35f, kFought = 0.8f;
constexpr float kCrouchedLift = 8, kChest = 0.4f;
constexpr float kWide = 16, kHeadWide = 7;  // the half width of a body, and of a head and a little
constexpr float kClose = 300;               // nearer than this he does not wait for his aim
constexpr int32_t kSteady = 12;             // an aim spread as good as settled
constexpr float kHideWithin = 420;          // units of way to a place out of sight
constexpr float kThere = 20;
constexpr int32_t kHurt = 35, kHideMs = 2500, kHideReloadMs = 5000, kHideAgainMs = 6000;
constexpr float kStrayAt = 8192;  // the range a gun's stray is given at

constexpr std::array<int32_t, 9> kNearGuns = {
    gc::kRtcwWeaponThompson, gc::kRtcwWeaponMp40,   gc::kRtcwWeaponSten,
    gc::kRtcwWeaponFg42,     gc::kRtcwWeaponVenom,  gc::kRtcwWeaponColt,
    gc::kRtcwWeaponLuger,    gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand};
constexpr std::array<int32_t, 9> kFarGuns = {
    gc::kRtcwWeaponFg42,  gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand,
    gc::kRtcwWeaponMp40,  gc::kRtcwWeaponColt,   gc::kRtcwWeaponThompson,
    gc::kRtcwWeaponLuger, gc::kRtcwWeaponSten,   gc::kRtcwWeaponVenom};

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
  return place(r, who) + sh::Vec3f{0, 0, up};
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

int32_t rtcw_tester_gun(const gc::RtcwPlayerState& ps, float away) {
  const bool far_out = ps.weapon == gc::kRtcwWeaponMauser || ps.weapon == gc::kRtcwWeaponGarand;
  const std::span<const int32_t> guns =
      away > (far_out ? kFarStill : kFar) ? std::span(kFarGuns) : std::span(kNearGuns);
  for (const int32_t gun : guns)
    if (loaded(ps, gun)) return gun;
  return gc::kRtcwWeaponKnife;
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
  if (knife || gun == nullptr || foe.away < kClose || ps.aim_spread < kSteady) return true;
  const float strays =
      float(gun->stray) * gc::rtcw_sp_shake(ps.weapon, ps.aim_spread) * foe.away / kStrayAt;
  return strays < (foe.head ? kHeadWide : kWide);
}

bool rtcw_tester_reloads(const gc::RtcwPlayerState& ps) {
  const int32_t clip = ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(ps.weapon))];
  return ps.weapon != gc::kRtcwWeaponKnife && clip < gc::rtcw_sp_weapon(ps.weapon).clip_most &&
         ps.ammo[size_t(gc::rtcw_sp_ammo_slot(ps.weapon))] > 0;
}

bool rtcw_tester_empty(const gc::RtcwPlayerState& ps) {
  return rtcw_tester_reloads(ps) && ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(ps.weapon))] == 0;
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
