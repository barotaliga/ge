// Return to Castle Wolfenstein's multiplayer classes (rtcw_mp_classes.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer outfits: the guns' rounds, each class's
// ge:summary tools
// ge:keywords rtcw rtcw-classes loadout spawn-weapon outfit magazine rtcw_mp_outfit
// ge:skill classic shooter
// ge:test tests/rtcw_mp_classes_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"

#include <algorithm>
#include <span>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"

namespace ge::classic {

namespace {

// `weapon` put in the player's pack with `loaded` rounds in it and `spare` beside.
void pack(RtcwPlayerState& ps, int32_t weapon, int32_t loaded, int32_t spare) {
  const RtcwMpWeaponRow& row = rtcw_mp_weapon(weapon);
  ps.weapons[weapon / 32] |= int32_t(1U << (weapon % 32));
  ps.ammo[row.ammo_of] = spare;
  ps.ammo_clip[row.clip_of] = loaded;
}

struct Gun {
  int32_t asked = 0, weapon = 0;
  int32_t loaded = 0, spare = 0;  // a soldier's
  bool heavy = false;             // a soldier's alone
};

constexpr Gun kGuns[] = {
    {kRtcwMpGunMp40, kRtcwMpWeaponMp40, 32, 64},
    {kRtcwMpGunThompson, kRtcwMpWeaponThompson, 30, 60},
    {kRtcwMpGunSten, kRtcwMpWeaponSten, 32, 64},
    {kRtcwMpGunMauser, kRtcwMpWeaponMauser, 10, 10, true},
    {kRtcwMpGunPanzerfaust, kRtcwMpWeaponPanzerfaust, 0, 4, true},
    // These two keep what they fire beside them, not in a magazine: the count is the "loaded" one.
    {kRtcwMpGunVenom, kRtcwMpWeaponVenom, 500, 0, true},
    {kRtcwMpGunFlamethrower, kRtcwMpWeaponFlamethrower, 200, 0, true},
};

const Gun& gun_of(int32_t asked, bool axis) {
  const Gun* const at = std::ranges::find(kGuns, asked, &Gun::asked);
  return at != std::end(kGuns) ? *at : kGuns[axis ? 0 : 1];
}

void carry_gun(RtcwPlayerState& ps, RtcwMpOutfit& want) {
  constexpr int32_t kEngineerSpare = 32;
  const bool picks = want.play_as == kRtcwMpSoldier || want.play_as == kRtcwMpLieutenant;
  const Gun* gun = &gun_of(picks ? want.gun : 0, want.axis);
  if (want.play_as == kRtcwMpLieutenant && want.gun > kRtcwMpGunSten) {
    gun = &gun_of(0, want.axis);
    want.gun = gun->asked;
  }
  int32_t spare = gun->spare;
  if (want.play_as == kRtcwMpLieutenant) spare = gun->loaded;
  if (want.play_as == kRtcwMpEngineer) spare = kEngineerSpare;
  if (want.play_as == kRtcwMpMedic) spare = 0;
  pack(ps, gun->weapon, gun->loaded, spare);
  // The scope is a gun of its own that shares the rifle's rounds.
  if (gun->weapon == kRtcwMpWeaponMauser) pack(ps, kRtcwMpWeaponSniperrifle, 10, 10);
  ps.weapon = gun->weapon;
}

// A tool or a charge: what a class has beside its guns.
struct Tool {
  int32_t weapon = 0, loaded = 0, spare = 0;
};

constexpr Tool kEngineers[] = {{kRtcwMpWeaponDynamite, 1, 0}, {kRtcwMpWeaponPliers, 1, 1}};
constexpr Tool kMedics[] = {{kRtcwMpWeaponMedicSyringe, 10, 0}, {kRtcwMpWeaponMedkit, 1, 1}};
constexpr Tool kLieutenants[] = {
    {kRtcwMpWeaponAmmo, 1, 0}, {kRtcwMpWeaponArty, 1, 0}, {kRtcwMpWeaponSmokeGrenade, 1, 1}};

std::span<const Tool> tools_of(int32_t play_as, bool knives_only) {
  if (play_as == kRtcwMpEngineer) return kEngineers;
  if (play_as == kRtcwMpMedic) return kMedics;
  if (play_as == kRtcwMpLieutenant && !knives_only) return kLieutenants;
  return {};
}

int32_t grenades_of(int32_t play_as) {
  constexpr int32_t kEach[] = {4, 1, 8, 1};
  return play_as >= 0 && play_as < 4 ? kEach[play_as] : kEach[0];
}

}  // namespace

void rtcw_mp_outfit(RtcwPlayerState& ps, RtcwMpOutfit& want) {
  constexpr int32_t kLongReady = -999999;  // the class weapon's last use, long ago
  constexpr int32_t kUnsetRounds = 0x40404040;
  constexpr int32_t kPistolLoaded = 8, kPistolSpare = 24, kKnifeFightSyringes = 20;
  ps.class_weapon_time = kLongReady;
  ps.stats[kRtcwStatPlayerClass] = ps.team = want.play_as;
  std::ranges::fill(ps.weapons, 0);
  std::ranges::fill(ps.ammo, 0);
  std::ranges::fill(ps.ammo_clip, 0);
  // No weapon's own slot, but it is sent: the original leaves this number there.
  ps.ammo[0] = kUnsetRounds;
  pack(ps, kRtcwMpWeaponKnife, 0, 1);
  ps.weapon = kRtcwMpWeaponKnife;
  ps.weapon_state = 0;
  for (const Tool& t : tools_of(want.play_as, want.knives_only))
    pack(ps, t.weapon, t.loaded, t.spare);
  if (want.knives_only) {
    if (want.play_as == kRtcwMpMedic) pack(ps, kRtcwMpWeaponMedicSyringe, kKnifeFightSyringes, 0);
    return;
  }
  if (want.play_as == kRtcwMpLieutenant) ps.stats[kRtcwStatKeys] |= 1 << kRtcwMpKeyBinocs;
  pack(ps, want.axis ? kRtcwMpWeaponLuger : kRtcwMpWeaponColt, kPistolLoaded, kPistolSpare);
  pack(ps, want.axis ? kRtcwMpWeaponGrenadeLauncher : kRtcwMpWeaponGrenadePineapple,
       grenades_of(want.play_as), 0);
  carry_gun(ps, want);
}

int32_t rtcw_mp_health(int32_t medics) {
  constexpr int32_t kBare = 100, kPerMedic = 10, kMost = 125;
  return std::min(kBare + kPerMedic * medics, kMost);
}

}  // namespace ge::classic
