// RETURN TO CASTLE WOLFENSTEIN'S SINGLE PLAYER WEAPONS: the weapon numbers and each weapon's
// ammunition row. The number is shared: a command's weapon, a player state's weapon and its ammo
// and clip lists, an entity's weapon and an item's tag all use it, so the order is fixed.
//
// A row says how much ammunition a weapon's kind can be carried (`ammo_most`), what one shot
// spends (`uses`), how much a clip holds (`clip_most`), how long a reload, the readying before a
// shot and the gap after one take (ms), how long it may fire before it overheats and how fast it
// cools (ms of firing a second; both 0 for a weapon that does not heat), and the cause of death it
// gives. Only the weapons up to the gauntlet have rows: the multiplayer and effect numbers past it
// (the scoped rifle by its own number, the smoke grenade, the medic's needle, the mortar, the
// big explosion) have none and read as zeros.
//
// Some weapons are another one's second mode (`rtcw_sp_weapon_alternate`): the luger and its
// silencer, the colt and two colts, the mauser and its scope, the garand and its scope, the FG42
// and its scope. The pair names each other both ways.
//
// ge:summary Return to Castle Wolfenstein's single player weapon numbers and ammunition rows
// ge:keywords rtcw rtcw-weapons weapon-number ammo-table max-ammo clip reload fire-delay
// ge:keywords next-shot overheat cool-rate means-of-death alternate-weapon silencer scope akimbo
// ge:keywords rtcw_sp_weapon rtcw_sp_weapon_alternate rtcw_death
// ge:skill classic shooter
// ge:test tests/rtcw_sp_items_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>

namespace ge::classic {

enum RtcwWeapon : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwWeaponNone = 0,
  kRtcwWeaponKnife,
  kRtcwWeaponLuger,
  kRtcwWeaponMp40,
  kRtcwWeaponMauser,
  kRtcwWeaponFg42,
  kRtcwWeaponGrenadeLauncher,  // the German stick grenade
  kRtcwWeaponPanzerfaust,
  kRtcwWeaponVenom,
  kRtcwWeaponFlamethrower,
  kRtcwWeaponTesla,
  kRtcwWeaponColt,  // 11
  kRtcwWeaponThompson,
  kRtcwWeaponGarand,
  kRtcwWeaponGrenadePineapple,
  kRtcwWeaponSniperrifle,   // 15: the mauser's scope
  kRtcwWeaponSnooperscope,  // the garand's scope
  kRtcwWeaponFg42scope,
  kRtcwWeaponSten,
  kRtcwWeaponSilencer,
  kRtcwWeaponAkimbo,  // 20
  kRtcwWeaponClassSpecial,
  kRtcwWeaponDynamite,
  kRtcwWeaponMonsterAttack1,
  kRtcwWeaponMonsterAttack2,
  kRtcwWeaponMonsterAttack3,  // 25
  kRtcwWeaponGauntlet,
  kRtcwWeaponSniper,
  kRtcwWeaponGrenadeSmoke,
  kRtcwWeaponMedicHeal,
  kRtcwWeaponMortar,  // 30
  kRtcwWeaponVeryBigExplosion,
  kRtcwWeaponCount,  // 32
};

// The causes of death, in the game's numbering (an obituary carries the number).
enum RtcwDeath : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwDeathUnknown = 0,
  kRtcwDeathShotgun,
  kRtcwDeathGauntlet,
  kRtcwDeathMachinegun,
  kRtcwDeathGrenade,
  kRtcwDeathGrenadeSplash,
  kRtcwDeathRocket,
  kRtcwDeathRocketSplash,
  kRtcwDeathRailgun,
  kRtcwDeathLightning,
  kRtcwDeathBfg,  // 10
  kRtcwDeathBfgSplash,
  kRtcwDeathKnife,
  kRtcwDeathKnife2,
  kRtcwDeathKnifeStealth,
  kRtcwDeathLuger,
  kRtcwDeathColt,
  kRtcwDeathMp40,
  kRtcwDeathThompson,
  kRtcwDeathSten,
  kRtcwDeathMauser,  // 20
  kRtcwDeathSniperrifle,
  kRtcwDeathGarand,
  kRtcwDeathSnooperscope,
  kRtcwDeathSilencer,
  kRtcwDeathAkimbo,
  kRtcwDeathBar,
  kRtcwDeathFg42,
  kRtcwDeathFg42scope,
  kRtcwDeathPanzerfaust,
  kRtcwDeathRocketLauncher,  // 30
  kRtcwDeathGrenadeLauncher,
  kRtcwDeathVenom,
  kRtcwDeathVenomFull,
  kRtcwDeathFlamethrower,
  kRtcwDeathTesla,
  kRtcwDeathSpeargun,
  kRtcwDeathSpeargunCo2,
  kRtcwDeathGrenadePineapple,
  kRtcwDeathCross,
  kRtcwDeathMortar,  // 40
  kRtcwDeathMortarSplash,
  kRtcwDeathKicked,
  kRtcwDeathGrabber,
  kRtcwDeathDynamite,
  kRtcwDeathDynamiteSplash,
  kRtcwDeathAirstrike,
  kRtcwDeathWater,
  kRtcwDeathSlime,
  kRtcwDeathLava,
  kRtcwDeathCrush,  // 50
  kRtcwDeathTelefrag,
  kRtcwDeathFalling,
  kRtcwDeathSuicide,
  kRtcwDeathTargetLaser,
  kRtcwDeathTriggerHurt,
  kRtcwDeathGrapple,
  kRtcwDeathExplosive,
  kRtcwDeathPoisonGas,
  kRtcwDeathZombieSpit,
  kRtcwDeathZombieSpitSplash,  // 60
  kRtcwDeathZombieSpirit,
  kRtcwDeathZombieSpiritSplash,
  kRtcwDeathLoperLeap,
  kRtcwDeathLoperGround,
  kRtcwDeathLoperHit,
  kRtcwDeathLtArtillery,
  kRtcwDeathLtAirstrike,
  kRtcwDeathEngineer,
  kRtcwDeathMedic,
  kRtcwDeathBat,  // 70
  kRtcwDeathCount,
};

struct RtcwSpWeapon {
  int32_t ammo_most = 0;
  int32_t uses = 0;
  int32_t clip_most = 0;
  int32_t reload_ms = 0;
  int32_t ready_ms = 0;  // from pressing fire to the first shot
  int32_t next_shot_ms = 0;
  int32_t heat_most_ms = 0;
  int32_t cool_per_s = 0;
  RtcwDeath death = kRtcwDeathUnknown;
};

// The weapon's row; a number without one (past the gauntlet, or out of range) reads all zeros.
const RtcwSpWeapon& rtcw_sp_weapon(int32_t weapon);
// The weapon's other mode, or kRtcwWeaponNone.
RtcwWeapon rtcw_sp_weapon_alternate(int32_t weapon);

}  // namespace ge::classic
