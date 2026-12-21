// The weapon a single player character fights with (rtcw_cast_arms.hpp).
//
// ge:summary Return to Castle Wolfenstein's character weapons: special attacks, choice
// ge:keywords rtcw cast weapon-choice weapon-range usable ammo refill monster-attack
// ge:skill shooter
// ge:test tests/rtcw_cast_arms_test.cpp
#include "shooters_edge/rtcw/server/rtcw_cast_arms.hpp"

#include <algorithm>
#include <limits>

#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
using C = gc::RtcwCastCharacter;

constexpr float kAnyFar = std::numeric_limits<float>::max();
constexpr int32_t kUnseenMs = 1500;  // an enemy a look missed this lately is not in sight

// A special attack: how far it reaches, how long it waits after its last use, and how far off
// its enemy must be.
struct Special {
  C character;
  int32_t weapon;
  float range;
  int32_t wait_ms = 0;
  float least = 0, most = kAnyFar;
  bool wants_enemy = false;
  bool wants_sight = false;
};

constexpr int32_t kOne = gc::kRtcwWeaponMonsterAttack1, kTwo = gc::kRtcwWeaponMonsterAttack2,
                  kThree = gc::kRtcwWeaponMonsterAttack3;
constexpr int32_t kOnce = 9999999;
constexpr float kTeslaNear = 799.99994f;  // short of 800
constexpr std::array<Special, 18> kSpecials{{
    {C::kBlackGuard, kOne, 48, 5000, 0, 48, true},
    {C::kHeinrich, kOne, 120},
    {C::kHeinrich, kTwo, 8000, 6000},
    {C::kHeinrich, kThree, 50000, 7000},
    {C::kHelga, kOne, 80},
    {C::kHelga, kTwo, 1900, 8000, 80, 2000, true, true},
    {C::kLoper, kOne, 60},
    {C::kLoper, kTwo, 8000},  // its wait is by whether it pursues (leap_ready)
    {C::kLoper, kThree, 200, 3500, 0, 200, true},
    {C::kStimRocket, kOne, 3000, 7000, 300, kAnyFar, true},
    {C::kStimTesla, kOne, 800, 7000, 300, kAnyFar, true},
    {C::kWarriorZombie, kOne, 80},
    {C::kWarriorZombie, kTwo, 3000, kOnce},
    {C::kWarriorZombie, kThree, 2000, 7000, 120, 2000, true},
    {C::kZombie, kOne, 325, 4000, 0, 1200, true},
    {C::kZombie, kTwo, 1000, 6000, 64, 1200, true, true},
    {C::kZombie, kThree, 44},
    // the tesla in a stim soldier's left hand only strikes near
    {C::kStimTesla, gc::kRtcwWeaponTesla, 670, 0, 0, kTeslaNear, true},
}};

const Special* special_of(C character, int32_t weapon) {
  const auto* it = std::find_if(kSpecials.begin(), kSpecials.end(), [&](const Special& s) {
    return s.character == character && s.weapon == weapon;
  });
  return it == kSpecials.end() ? nullptr : it;
}

// A loper's leap: any time to get out of trouble; on the way to an enemy 4.5 s apart, past 200
// units and with nothing between.
constexpr int32_t kLeapWaitMs = 4500;
constexpr float kLeapLeast = 200;
// A giant's stomp reaches further after a rest from it.
constexpr int32_t kStompRestMs = 8000;
constexpr float kStompRange = 500;

constexpr float kTeslaFar = 2000;
constexpr int32_t kGrenadeWaitMs = 5000;
constexpr float kGrenadeLeast = 200;

// The other weapons' reach.
struct Reach {
  int32_t weapon;
  float range;
};
constexpr float kReach = 3000, kLongReach = 8000;
constexpr std::array<Reach, 9> kReaches{{
    {gc::kRtcwWeaponMauser, kLongReach},
    {gc::kRtcwWeaponGarand, kLongReach},
    {gc::kRtcwWeaponSniperrifle, kLongReach},
    {gc::kRtcwWeaponSnooperscope, kLongReach},
    {gc::kRtcwWeaponPanzerfaust, kLongReach},
    {gc::kRtcwWeaponGrenadeLauncher, 800},
    {gc::kRtcwWeaponGrenadePineapple, 800},
    {gc::kRtcwWeaponTesla, 670},
    {gc::kRtcwWeaponFlamethrower, 575},
}};

// Whether `wait_ms` have passed since the weapon was last used.
bool rested(const RtcwArms& arms, int32_t weapon, int32_t wait_ms, int32_t now) {
  const int32_t at = arms.fired_at[static_cast<size_t>(weapon)];
  return at == 0 || at < now - wait_ms;
}

// How much a character wants a weapon in its reach.
float want_of(int32_t weapon) {
  if (weapon == gc::kRtcwWeaponFlamethrower) return 2;
  return weapon == gc::kRtcwWeaponGauntlet ? 0.1f : 1;
}

bool changing_hands(int32_t state) {
  return state == gc::kRtcwSpHandsRaising || state == gc::kRtcwSpHandsRaisingToReload ||
         state == gc::kRtcwSpHandsDropping || state == gc::kRtcwSpHandsDroppingToReload;
}

}  // namespace

bool rtcw_cast_holds(const gc::RtcwPlayerState& ps, int32_t weapon) {
  constexpr int32_t kBits = 32;
  return ((static_cast<uint32_t>(ps.weapons[weapon / kBits]) >> (weapon % kBits)) & 1u) != 0;
}

bool rtcw_cast_grenade(int32_t weapon) {
  return weapon == gc::kRtcwWeaponGrenadeLauncher || weapon == gc::kRtcwWeaponGrenadePineapple;
}

bool rtcw_cast_monster_attack(int32_t weapon) { return weapon >= kOne && weapon <= kThree; }

gc::RtcwCastAttack rtcw_cast_attack_of(C character, int32_t weapon) {
  if (!rtcw_cast_monster_attack(weapon)) return gc::RtcwCastAttack::kNone;
  return gc::rtcw_cast_row(character).attacks[static_cast<size_t>(weapon - kOne)];
}

float rtcw_cast_arms_range(const RtcwArms& arms, const gc::RtcwPlayerState& ps,
                           const RtcwArmsNow& now, int32_t weapon) {
  if (now.character == C::kHeinrich && weapon == kOne &&
      arms.fired_at[static_cast<size_t>(weapon)] < now.now - kStompRestMs)
    return kStompRange;
  if (now.character == C::kSuperSoldier && weapon == gc::kRtcwWeaponTesla &&
      !rtcw_cast_holds(ps, gc::kRtcwWeaponPanzerfaust))
    return kTeslaFar;
  if (const Special* s = special_of(now.character, weapon)) return s->range;
  const auto* it = std::find_if(kReaches.begin(), kReaches.end(),
                                [&](const Reach& r) { return r.weapon == weapon; });
  return it == kReaches.end() ? kReach : it->range;
}

bool rtcw_cast_arms_loaded(const gc::RtcwPlayerState& ps, int32_t weapon) {
  if (weapon == gc::kRtcwWeaponGauntlet) return true;
  const int32_t in_hand =
      std::max(ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)], ps.ammo[gc::rtcw_sp_ammo_slot(weapon)]);
  return in_hand >= gc::rtcw_sp_weapon(weapon).uses;
}

bool rtcw_cast_arms_usable(const RtcwArms& arms, const RtcwArmsNow& now, int32_t weapon) {
  const bool enemy = now.enemy_away >= 0;
  if (rtcw_cast_grenade(weapon) || weapon == gc::kRtcwWeaponDynamite) {
    const bool near = now.enemy_away > 0 && now.enemy_away < kGrenadeLeast;
    return enemy && !near && now.throw_safe && rested(arms, weapon, kGrenadeWaitMs, now.now);
  }
  if (now.character == C::kLoper && weapon == kTwo) {
    if (!now.pursuing) return true;
    return now.enemy_away >= kLeapLeast && now.enemy_clear &&
           rested(arms, weapon, kLeapWaitMs, now.now);
  }
  const Special* s = special_of(now.character, weapon);
  if (s == nullptr) return true;
  if (s->wants_enemy && !(enemy && now.enemy_away >= s->least && now.enemy_away <= s->most))
    return false;
  if (s->wants_sight && now.enemy_missed_at > now.now - kUnseenMs) return false;
  return s->wait_ms == 0 || rested(arms, weapon, s->wait_ms, now.now);
}

void rtcw_cast_arms_choose(RtcwArms& arms, gc::RtcwPlayerState& ps, const RtcwArmsNow& now,
                           bool special) {
  if (changing_hands(ps.weapon_state)) return;
  const auto ready = [&](int32_t w) {
    return rtcw_cast_arms_loaded(ps, w) && rtcw_cast_arms_usable(arms, now, w);
  };
  if (arms.weapon != 0 && arms.by_script) {
    if (ready(arms.weapon)) return;
    arms.by_script = false;
  } else if (rtcw_cast_grenade(arms.weapon)) {
    arms.weapon = 0;
  }

  const float to_side = now.enemy_away - now.enemy_half;
  bool holds_any = false;
  int32_t best = -1;
  float best_worth = 0;
  constexpr float kInReach = 100;  // more than any want: a weapon that reaches comes first
  for (int32_t w = 0; w < gc::kRtcwWeaponCount; ++w) {
    if (rtcw_cast_grenade(w) || !rtcw_cast_holds(ps, w)) continue;
    if (!special && rtcw_cast_attack_of(now.character, w) != gc::RtcwCastAttack::kNone) continue;
    holds_any = true;
    if (!ready(w)) continue;
    const bool reaches = now.enemy_away >= 0 && rtcw_cast_arms_range(arms, ps, now, w) > to_side;
    const float worth = want_of(w) + (reaches ? kInReach : 0);
    if (worth < best_worth) continue;
    best = w;
    best_worth = worth;
  }
  if (best >= 0) arms.weapon = best;
  if (holds_any || rtcw_cast_monster_attack(arms.weapon)) return;
  arms.weapon = 0;
  if (ps.weapons[0] == 0 && ps.weapons[1] == 0) ps.weapon = 0;
}

void rtcw_cast_arms_fill(gc::RtcwPlayerState& ps, int32_t weapon) {
  int32_t& reserve = ps.ammo[gc::rtcw_sp_ammo_slot(weapon)];
  int32_t& clip = ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)];
  const int32_t moved = std::min(gc::rtcw_sp_weapon(weapon).clip_most - clip, reserve);
  if (moved <= 0) return;
  if (reserve < kRtcwEndlessAmmo) reserve -= moved;
  clip += moved;
}

void rtcw_cast_arms_give(gc::RtcwPlayerState& ps, const RtcwCastSetup& setup) {
  for (const RtcwCastWeapon& w : setup.weapons) ps.ammo[gc::rtcw_sp_ammo_slot(w.weapon)] = w.ammo;
  rtcw_cast_arms_stock(ps);
  for (int32_t w = gc::kRtcwWeaponLuger; w < gc::kRtcwWeaponCount; ++w) rtcw_cast_arms_fill(ps, w);
}

void rtcw_cast_arms_stock(gc::RtcwPlayerState& ps) {
  constexpr int32_t kEndlessPast = 800;
  // the weapons that never reload have their clips filled as their reserves are
  constexpr std::array<int32_t, 5> kNoReload{
      gc::kRtcwWeaponTesla, gc::kRtcwWeaponFlamethrower, gc::kRtcwWeaponGrenadeLauncher,
      gc::kRtcwWeaponGrenadePineapple, gc::kRtcwWeaponDynamite};
  for (int32_t w = gc::kRtcwWeaponKnife; w < gc::kRtcwWeaponCount; ++w) {
    int32_t& reserve = ps.ammo[gc::rtcw_sp_ammo_slot(w)];
    if (!rtcw_cast_monster_attack(w) && reserve <= kEndlessPast) continue;
    reserve = kRtcwEndlessAmmo;
    if (std::find(kNoReload.begin(), kNoReload.end(), w) != kNoReload.end())
      rtcw_cast_arms_fill(ps, w);
  }
}

}  // namespace shooters_edge::server
