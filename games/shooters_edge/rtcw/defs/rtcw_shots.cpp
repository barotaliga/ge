// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (each gun's damage and stray: numbers the game fixes)
//
// Return to Castle Wolfenstein's guns when they fire (rtcw_shots.hpp): the table and its rules.
//
// ge:summary Return to Castle Wolfenstein's gun table, aim shake, scope sway, headshot and armour
// ge:summary rules
// ge:keywords rtcw shots gun-table damage stray shake sway headshot armor
// ge:skill shooter classic
// ge:test tests/rtcw_shots_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::classic {

namespace {

using C = RtcwCastCharacter;
using ge::shooter::Vec3f;

constexpr std::array<RtcwGun, 15> kGuns = {{
    {kRtcwWeaponKnife, 5, 0, false},
    {kRtcwWeaponLuger, 6, 600, false},
    {kRtcwWeaponSilencer, 6, 900, false},
    {kRtcwWeaponColt, 8, 700, false},
    {kRtcwWeaponAkimbo, 8, 700, false},
    {kRtcwWeaponMp40, 6, 1000, false},
    {kRtcwWeaponThompson, 8, 1200, false},
    {kRtcwWeaponSten, 10, 1200, false},
    {kRtcwWeaponMauser, 20, 400, false},
    {kRtcwWeaponGarand, 25, 500, false},
    {kRtcwWeaponFg42, 15, 800, false},
    {kRtcwWeaponVenom, 12, 1000, false},
    {kRtcwWeaponSniperrifle, 55, 300, true},
    {kRtcwWeaponSnooperscope, 25, 300, true},
    {kRtcwWeaponFg42scope, 15, 300, true},
}};

// One axis of a scope's sway: a swing of `degrees`, `per_second` times a second, which never dies
// down below `least` of itself.
struct Swing {
  float degrees, per_second, least;
};
constexpr Swing kNod{0.13f, 0.24f, 0.1f}, kDrift{0.7f, 0.12f, 0.2f};

float swung(const Swing& s, float shake, int32_t now_ms) {
  constexpr double kTurn = 6.283185307179586;
  const double turns = double(now_ms) / 1000.0 * double(s.per_second);
  return s.degrees * float(ge::core::libm::sin(turns * kTurn)) * (shake + s.least);
}

bool one_of(C who, std::initializer_list<C> list) {
  return std::find(list.begin(), list.end(), who) != list.end();
}

// The people: a headshot kills them, whatever they had left.
bool frail(C who) {
  return one_of(who, {C::kSoldier, C::kAmerican, C::kEliteGuard, C::kPartisan, C::kCivilian});
}

bool through_scope(int32_t cause) {
  return cause == kRtcwDeathSniperrifle || cause == kRtcwDeathSnooperscope;
}

// The guns whose rounds can find a head (the venom's cannot).
bool finds_heads(int32_t cause) {
  static constexpr int32_t kCauses[] = {kRtcwDeathLuger,  kRtcwDeathSilencer, kRtcwDeathColt,
                                        kRtcwDeathAkimbo, kRtcwDeathMp40,     kRtcwDeathThompson,
                                        kRtcwDeathSten,   kRtcwDeathBar,      kRtcwDeathMauser,
                                        kRtcwDeathGarand, kRtcwDeathFg42,     kRtcwDeathFg42scope};
  return through_scope(cause) ||
         std::find(std::begin(kCauses), std::end(kCauses), cause) != std::end(kCauses);
}

}  // namespace

const RtcwGun* rtcw_sp_gun(int32_t weapon) {
  for (const RtcwGun& g : kGuns)
    if (g.weapon == weapon) return &g;
  return nullptr;
}

int32_t rtcw_sp_round_damage(const RtcwGun& gun, bool by_cast) {
  return by_cast && gun.weapon == kRtcwWeaponVenom ? gun.damage / 2 : gun.damage;
}

float rtcw_sp_shake(int32_t weapon, int32_t aim_spread) {
  constexpr float kPistol = 0.4f, kTube = 0.3f, kShoulder = 0.15f;
  const bool pistol = weapon == kRtcwWeaponLuger || weapon == kRtcwWeaponSilencer ||
                      weapon == kRtcwWeaponColt || weapon == kRtcwWeaponAkimbo;
  const float least = pistol ? kPistol : weapon == kRtcwWeaponPanzerfaust ? kTube : kShoulder;
  return std::min(float(aim_spread) / 255.0f + least, 1.0f);
}

float rtcw_sp_cast_shake(float accuracy) { return 2 * (1 - std::max(accuracy, 0.0001f)); }

Vec3f rtcw_sp_sway(Vec3f view, int32_t aim_spread, int32_t now_ms) {
  const float shake = float(aim_spread) / 255.0f;
  return {view.x + swung(kNod, shake, now_ms), view.y + swung(kDrift, shake, now_ms), view.z};
}

RtcwRecoil rtcw_sp_recoil(int32_t weapon) {
  if (weapon == kRtcwWeaponSniperrifle) return {0.8f, 0.5f};
  if (weapon == kRtcwWeaponSnooperscope) return {0.9f, 0.5f};
  if (weapon == kRtcwWeaponFg42scope) return {0.07f, 0};
  return {};
}

Vec3f rtcw_sp_recoil_step(RtcwRecoil shot, int32_t since, float up_dice, float side_dice) {
  // The climb eases off over the whole of it and at last sinks back; the drift changes in thirds.
  // The dice weigh the same all along.
  constexpr double kEase = 2.5;
  constexpr int32_t kThird = kRtcwRecoilMs / 3;
  constexpr float kClimb = 0.25f, kAside = 0.2f;
  const auto climb = float(ge::core::libm::cos(kEase * since / kRtcwRecoilMs));
  const int32_t third = since / kThird;
  const auto drift = float(ge::core::libm::cos(1.0 - third));
  return {-kClimb * shot.up * (climb + up_dice), kAside * (shot.aside * drift + side_dice), 0};
}

Vec3f rtcw_shot_mark(Vec3f at, Vec3f from) {
  const auto back = [](float v, float to) { return to <= v ? std::floor(v) : std::ceil(v); };
  return {back(at.x, from.x), back(at.y, from.y), back(at.z, from.z)};
}

bool rtcw_sp_head_counts(const RtcwHit& hit) {
  constexpr int32_t kHardest = 3;
  // A character's scope always finds heads; its other guns only at the hardest skill.
  if (hit.by_cast && through_scope(hit.cause)) return true;
  if (hit.by_cast && hit.skill != kHardest) return false;
  if (one_of(hit.target, {C::kZombie, C::kWarriorZombie, C::kHelga, C::kLoper, C::kVenom}))
    return false;
  return finds_heads(hit.cause);
}

int32_t rtcw_sp_head_take(const RtcwHit& hit, int32_t take) {
  // The black guard's helmet stops the first one short of killing him.
  const bool helmet = hit.target == C::kBlackGuard && !hit.bare_head;
  const bool dies = frail(hit.target) || (hit.target == C::kBlackGuard && !helmet);
  if (dies && !hit.by_cast && !hit.through) return kRtcwHeadKills;
  return hit.head_guarded ? 0 : 2 * take;
}

int32_t rtcw_sp_body_take(const RtcwHit& hit, int32_t take) {
  const bool snooper = hit.cause == kRtcwDeathSnooperscope || hit.cause == kRtcwDeathGarand;
  const bool man = frail(hit.target) || hit.target == C::kBlackGuard;
  return snooper && man && !hit.by_cast && !hit.through ? kRtcwHeadKills : take;
}

int32_t rtcw_armour_keeps(int32_t damage, int32_t armour) {
  constexpr double kShare = 0.66;
  return std::min(int32_t(std::ceil(damage * kShare)), armour);
}

bool rtcw_sp_blade_proof(RtcwCastCharacter target) {
  return one_of(target, {C::kProtosoldier, C::kSuperSoldier, C::kHeinrich});
}

}  // namespace ge::classic
