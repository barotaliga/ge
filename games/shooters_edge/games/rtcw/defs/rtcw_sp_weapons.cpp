// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the single player ammunition rows and weapon pairs: numbers the game fixes)
//
// Return to Castle Wolfenstein's single player weapon rows and second modes
// (rtcw_sp_weapons.hpp).
//
// ge:summary Return to Castle Wolfenstein's single player ammunition rows and weapon pairs
// ge:keywords rtcw rtcw-weapons ammo-table alternate-weapon
// ge:skill classic shooter
// ge:test tests/rtcw_sp_items_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace ge::classic {

namespace {

constexpr int32_t k9mm = 300;
constexpr int32_t k45 = 300;
constexpr int32_t kVenom = 1000;
constexpr int32_t kMauser = 200;
constexpr int32_t kGarand = 10;
constexpr int32_t kLow = 100;     // machine guns, the tesla, the flamethrower
constexpr int32_t kHigh = 100;    // the rifles
constexpr int32_t kPistol = 100;  // the pistols
constexpr int32_t kShoulder = 50;
constexpr int32_t kThrow = 250;  // grenades and dynamite

// ammo, uses, clip, reload, ready, next shot, heat, cool, death
constexpr RtcwSpWeapon kRows[kRtcwWeaponSniper] = {
    {0, 0, 0, 0, 50, 0, 0, 0, kRtcwDeathUnknown},                       // none
    {999, 0, 999, 0, 50, 200, 0, 0, kRtcwDeathKnife},                   // knife
    {k9mm, 1, 8, 1500, kPistol, 400, 0, 0, kRtcwDeathLuger},            // luger
    {k9mm, 1, 32, 2600, kLow, 100, 0, 0, kRtcwDeathMp40},               // mp40
    {kMauser, 1, 10, 2500, kHigh, 1200, 0, 0, kRtcwDeathMauser},        // mauser
    {kMauser, 1, 20, 2000, kLow, 200, 0, 0, kRtcwDeathFg42},            // fg42
    {15, 1, 15, 1000, kThrow, 1600, 0, 0, kRtcwDeathGrenadeLauncher},   // grenade
    {5, 1, 1, 1000, kShoulder, 2000, 0, 0, kRtcwDeathPanzerfaust},      // panzerfaust
    {kVenom, 1, 500, 3000, 750, 45, 5000, 200, kRtcwDeathVenom},        // venom
    {150, 1, 150, 1000, kLow, 50, 0, 0, kRtcwDeathFlamethrower},        // flamethrower
    {300, 1, 300, 1000, kLow, 0, 0, 0, kRtcwDeathTesla},                // tesla
    {k45, 1, 8, 1500, kPistol, 400, 0, 0, kRtcwDeathColt},              // colt
    {k45, 1, 30, 2400, kLow, 120, 0, 0, kRtcwDeathThompson},            // thompson
    {kGarand, 1, 5, 2500, kHigh, 1200, 0, 0, kRtcwDeathGarand},         // garand
    {15, 1, 15, 1000, kThrow, 1600, 0, 0, kRtcwDeathGrenadePineapple},  // pineapple
    {kMauser, 1, 10, 3000, 0, 1700, 0, 0, kRtcwDeathSniperrifle},       // mauser scope
    {kGarand, 1, 5, 3000, 0, 1200, 0, 0, kRtcwDeathSnooperscope},       // garand scope
    {kMauser, 1, 20, 2000, kLow, 200, 0, 0, kRtcwDeathFg42scope},       // fg42 scope
    {k9mm, 1, 32, 3100, kLow, 110, 700, 300, kRtcwDeathSten},           // sten
    {k9mm, 1, 8, 1500, kPistol, 400, 0, 0, kRtcwDeathSilencer},         // silencer
    {k45, 1, 8, 2700, kPistol, 200, 0, 0, kRtcwDeathAkimbo},            // two colts
    {999, 0, 999, 0, 50, 0, 0, 0, kRtcwDeathUnknown},                   // class special
    {10, 1, 10, 1000, kThrow, 1600, 0, 0, kRtcwDeathDynamite},          // dynamite
    {999, 0, 999, 0, 50, 0, 0, 0, kRtcwDeathUnknown},                   // monster 1
    {999, 0, 999, 0, 50, 0, 0, 0, kRtcwDeathUnknown},                   // monster 2
    {999, 0, 999, 0, 50, 0, 0, 0, kRtcwDeathUnknown},                   // monster 3
    {999, 0, 999, 0, 50, 0, 0, 0, kRtcwDeathUnknown},                   // gauntlet
};

constexpr RtcwSpWeapon kNoRow{};

}  // namespace

const RtcwSpWeapon& rtcw_sp_weapon(int32_t weapon) {
  if (weapon < 0 || weapon >= kRtcwWeaponSniper) {
    return kNoRow;
  }
  return kRows[weapon];
}

RtcwWeapon rtcw_sp_weapon_alternate(int32_t weapon) {
  switch (weapon) {
    case kRtcwWeaponLuger:
      return kRtcwWeaponSilencer;
    case kRtcwWeaponSilencer:
      return kRtcwWeaponLuger;
    case kRtcwWeaponColt:
      return kRtcwWeaponAkimbo;
    case kRtcwWeaponAkimbo:
      return kRtcwWeaponColt;
    case kRtcwWeaponMauser:
      return kRtcwWeaponSniperrifle;
    case kRtcwWeaponSniperrifle:
      return kRtcwWeaponMauser;
    case kRtcwWeaponGarand:
      return kRtcwWeaponSnooperscope;
    case kRtcwWeaponSnooperscope:
      return kRtcwWeaponGarand;
    case kRtcwWeaponFg42:
      return kRtcwWeaponFg42scope;
    case kRtcwWeaponFg42scope:
      return kRtcwWeaponFg42;
    default:
      return kRtcwWeaponNone;
  }
}

}  // namespace ge::classic
