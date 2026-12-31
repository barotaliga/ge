// A match's deaths and missiles in the match scan's words (rtcw_moments.hpp).
//
// ge:summary The tables from Return to Castle Wolfenstein's causes and weapons to scan words
// ge:keywords rtcw action-replay death-word launch rtcw_moment_word rtcw_moment_shot
// ge:skill shooter replay
// ge:test tests/rtcw_replays_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_moments.hpp"

#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
using ge::shooter::Launch;

namespace {

constexpr int32_t kMissile = 3;  // the entity's type

Launch launch_of(int32_t weapon, const gc::RtcwWorn* worn) {
  if (const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(worn, weapon); arm != nullptr) {
    if (arm->name == "rocket launcher") return Launch::rocket;
    if (arm->name == "grenade launcher") return Launch::grenade;
    return arm->name == "railgun" ? Launch::slug : Launch::none;
  }
  switch (weapon) {
    case gc::kRtcwMpWeaponPanzerfaust:
      return Launch::rocket;
    case gc::kRtcwMpWeaponGrenadeLauncher:
    case gc::kRtcwMpWeaponGrenadePineapple:
      return Launch::grenade;
    default:
      return Launch::none;
  }
}

// Whether `weapon` kills by `cause`: its own, or that of what it throws or launches.
bool kills_by(int32_t weapon, int32_t cause, const gc::RtcwWorn* worn) {
  if (gc::rtcw_mp_weapon(weapon).death == cause) return true;
  const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(worn, weapon);
  const gc::RtcwCharge* sent = arm != nullptr ? &arm->charge : gc::rtcw_mp_charge(weapon);
  return sent != nullptr && (sent->burst_death == cause || sent->strike_death == cause);
}

}  // namespace

const char* rtcw_moment_word(int32_t cause, const gc::RtcwWorn* worn) {
  if (cause >= gc::kRtcwMpDeathWater && cause <= gc::kRtcwMpDeathTriggerHurt) return "world";
  if (cause == gc::kRtcwDeathUnknown) return "world";
  for (int32_t weapon = 1; weapon < gc::kRtcwMpWeaponCount; ++weapon) {
    if (!kills_by(weapon, cause, worn)) continue;
    switch (launch_of(weapon, worn)) {
      case Launch::rocket:
        return "rl";
      case Launch::grenade:
        return "gl";
      case Launch::slug:
        return "rg";
      case Launch::none:
        break;
    }
  }
  return "gun";
}

Launch rtcw_moment_shot(const gc::RtcwEntityState& e, const gc::RtcwWorn* worn) {
  if (e.type != kMissile) return Launch::none;
  return launch_of(e.weapon, e.damage_flags == gc::kRtcwWornMissile ? worn : nullptr);
}

}  // namespace shooters_edge::client
