// RETURN TO CASTLE WOLFENSTEIN'S MULTIPLAYER WEAPONS: the weapon numbers and each weapon's
// ammunition row, the multiplayer release's own (its numbering differs from single player's past
// the tesla: it keeps the speargun, the second knife, the BAR, the rocket launcher, the class
// weapons and the tools in the list).
//
// A row says how much ammunition can be carried (`ammo_most`), what one shot spends (`uses`), how
// much a clip holds (`clip_most`), how long a reload, the readying before a shot and the gap after
// one take (ms), how long it may fire before it overheats and how fast it cools (ms of firing a
// second; both 0 for a weapon that does not heat), the cause of death it gives (the release's own
// numbering), its other mode (`alternate`; not always both ways: the proximity mine names the
// dynamite, the dynamite names nothing), and the lists its clip and its reserve are kept in (the
// item that gives the weapon says; 0 for a weapon no item gives, whose shots then come from slot
// 0).
//
// The rows are the ones a match is played with: each machine pistol keeps a reserve of its own, so
// running one dry leaves the pistol's rounds alone, and the venom gun overheats after a second and
// a quarter of firing.
//
// ge:summary Return to Castle Wolfenstein's multiplayer weapon numbers and ammunition rows
// ge:keywords rtcw rtcw-weapons multiplayer weapon-number ammo-table clip reload fire-delay
// ge:keywords next-shot overheat cool-rate alternate-weapon clip-slot ammo-slot rtcw_mp_weapon
// ge:skill classic shooter
// ge:test tests/rtcw_hands_test.cpp
#pragma once

#include <cstdint>

namespace ge::classic {

enum RtcwMpWeapon : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwMpWeaponNone = 0,
  kRtcwMpWeaponKnife,
  kRtcwMpWeaponLuger,
  kRtcwMpWeaponMp40,
  kRtcwMpWeaponMauser,
  kRtcwMpWeaponFg42,  // 5
  kRtcwMpWeaponGrenadeLauncher,
  kRtcwMpWeaponPanzerfaust,
  kRtcwMpWeaponVenom,
  kRtcwMpWeaponFlamethrower,
  kRtcwMpWeaponTesla,  // 10
  kRtcwMpWeaponSpeargun,
  kRtcwMpWeaponKnife2,
  kRtcwMpWeaponColt,
  kRtcwMpWeaponThompson,
  kRtcwMpWeaponGarand,  // 15
  kRtcwMpWeaponBar,
  kRtcwMpWeaponGrenadePineapple,
  kRtcwMpWeaponRocketLauncher,
  kRtcwMpWeaponSniperrifle,
  kRtcwMpWeaponSnooperscope,  // 20
  kRtcwMpWeaponVenomFull,
  kRtcwMpWeaponSpeargunCo2,
  kRtcwMpWeaponFg42scope,
  kRtcwMpWeaponBar2,
  kRtcwMpWeaponSten,  // 25
  kRtcwMpWeaponMedicSyringe,
  kRtcwMpWeaponAmmo,
  kRtcwMpWeaponArty,
  kRtcwMpWeaponSilencer,
  kRtcwMpWeaponAkimbo,  // 30
  kRtcwMpWeaponCross,
  kRtcwMpWeaponDynamite,
  kRtcwMpWeaponDynamite2,
  kRtcwMpWeaponProx,
  kRtcwMpWeaponMonsterAttack1,  // 35
  kRtcwMpWeaponMonsterAttack2,
  kRtcwMpWeaponMonsterAttack3,
  kRtcwMpWeaponSmoketrail,
  kRtcwMpWeaponGauntlet,
  kRtcwMpWeaponSniper,  // 40
  kRtcwMpWeaponMortar,
  kRtcwMpWeaponVeryBigExplosion,  // an aeroplane's explosion, no weapon
  kRtcwMpWeaponMedkit,
  kRtcwMpWeaponPliers,
  kRtcwMpWeaponSmokeGrenade,  // 45
  kRtcwMpWeaponBinoculars,
  kRtcwMpWeaponCount,  // 47
};

struct RtcwMpWeaponRow {
  int32_t ammo_most = 0;
  int32_t uses = 0;
  int32_t clip_most = 0;
  int32_t reload_ms = 0;
  int32_t ready_ms = 0;  // from pressing fire to the first shot
  int32_t next_shot_ms = 0;
  int32_t heat_most_ms = 0;
  int32_t cool_per_s = 0;
  int32_t death = 0;
  int32_t alternate = 0;
  int32_t clip_of = 0, ammo_of = 0;
};

// The weapon's row; a number out of range reads all zeros (the list's end has none of its own).
const RtcwMpWeaponRow& rtcw_mp_weapon(int32_t weapon);

}  // namespace ge::classic
