// A character's death worked out (rtcw_cast_harm.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters dying, worked out from the killing hit
// ge:keywords rtcw cast death second-life rebirth gib zombie dropped-weapon
// ge:skill shooter
// ge:test tests/rtcw_cast_harm_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_harm.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp"

namespace shooters_edge::server {

namespace {

using C = gc::RtcwCastCharacter;

constexpr int32_t kInPieces = -999;

// Too large to burst from one hit.
bool holds_together(C character) {
  return character == C::kHeinrich || character == C::kHelga || character == C::kSuperSoldier ||
         character == C::kProtosoldier;
}

RtcwFell zombie_falls(RtcwLife& life, const RtcwFatal& hit, ge::core::Rng& rng) {
  constexpr int32_t kBlastBursts = 20, kLiesLeast = 5000, kLiesSpread = 2000;
  if (life.over) return {RtcwFall::kNothing, hit.health + hit.take};
  life.died_at = hit.now;
  if (life.last || (hit.blast && hit.take > kBlastBursts) || hit.health <= kRtcwBurstHealth) {
    life.over = true;
    life.rises_at = life.rising_till = 0;
    return {RtcwFall::kBursts, kInPieces};
  }
  life.last = true;
  life.rising_till = 0;
  life.rises_at = hit.now + kLiesLeast + ge::core::int_in(rng, 0, kLiesSpread - 1);
  return {RtcwFall::kWaits, hit.health};
}

}  // namespace

RtcwFell rtcw_cast_falls(RtcwLife& life, const RtcwFatal& hit, ge::core::Rng& rng) {
  if (hit.character == C::kZombie && !hit.stays_down) return zombie_falls(life, hit, rng);
  if (hit.lying) return {RtcwFall::kNothing, hit.health};
  life.died_at = hit.now;
  // A body lies above the bursting health and one in pieces is under it, whatever its own was.
  if (hit.health > hit.bursts_at)
    return {RtcwFall::kLies, std::max(hit.health, kRtcwBurstHealth + 1)};
  if (!hit.guest && holds_together(hit.character)) return {RtcwFall::kLies, -1};
  life.over = true;
  return {RtcwFall::kBursts, std::min(hit.health, kRtcwBurstHealth)};
}

int32_t rtcw_cast_risen_health(float first) {
  constexpr float kLess = 50, kLeast = 30;
  return static_cast<int32_t>(std::max(first - kLess, kLeast));
}

int32_t rtcw_cast_dropped(C character, const gc::RtcwPlayerState& ps, int32_t weapon) {
  if (character == C::kZombie || character == C::kWarriorZombie || character == C::kLoper) return 0;
  if (weapon <= 0 || rtcw_cast_monster_attack(weapon) || !rtcw_cast_holds(ps, weapon)) return 0;
  switch (weapon) {
    case gc::kRtcwWeaponSnooperscope:
      weapon = gc::kRtcwWeaponGarand;
      break;
    case gc::kRtcwWeaponFg42scope:
      weapon = gc::kRtcwWeaponFg42;
      break;
    case gc::kRtcwWeaponAkimbo:
      weapon = gc::kRtcwWeaponColt;
      break;
    default:
      break;
  }
  return ps.ammo[gc::rtcw_sp_ammo_slot(weapon)] > 0 ? weapon : 0;
}

}  // namespace shooters_edge::server
