// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the multiplayer ammunition rows, weapon pairs and the lists each weapon's ammunition is kept
// in: numbers the game fixes)
//
// Return to Castle Wolfenstein's multiplayer weapon rows (rtcw_mp_weapons.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer ammunition rows
// ge:keywords rtcw rtcw-weapons multiplayer ammo-table
// ge:skill classic shooter
// ge:test tests/rtcw_hands_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"

namespace ge::classic {

namespace {

// ammo, uses, clip, reload, ready, next shot, heat, cool, death, other mode, clip list, reserve
constexpr RtcwMpWeaponRow kRows[kRtcwMpWeaponCount] = {
    {0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0},                   // none
    {999, 0, 999, 0, 50, 200, 0, 0, 12, 0, 1, 1},            // knife
    {300, 1, 8, 1500, 100, 400, 0, 0, 15, 29, 2, 2},         // luger
    {300, 1, 32, 2600, 100, 100, 0, 0, 17, 0, 3, 3},         // mp40
    {50, 1, 10, 2500, 100, 1200, 0, 0, 20, 19, 4, 4},        // mauser
    {500, 1, 20, 2000, 100, 200, 0, 0, 27, 23, 0, 0},        // fg42
    {15, 1, 15, 1000, 250, 1600, 0, 0, 31, 0, 6, 6},         // grenade_launcher
    {5, 1, 1, 1000, 750, 2000, 0, 0, 29, 0, 7, 7},           // panzerfaust
    {1000, 1, 500, 3000, 750, 45, 1250, 200, 32, 21, 8, 8},  // venom
    {200, 1, 200, 1000, 100, 50, 0, 0, 34, 0, 9, 9},         // flamethrower
    {300, 1, 300, 1000, 100, 0, 0, 0, 35, 0, 0, 0},          // tesla
    {50, 1, 50, 1000, 100, 1200, 0, 0, 36, 22, 0, 0},        // speargun
    {999, 0, 999, 0, 50, 200, 0, 0, 13, 0, 12, 12},          // knife2
    {300, 1, 8, 1500, 100, 400, 0, 0, 16, 30, 13, 13},       // colt
    {300, 1, 30, 2400, 100, 120, 0, 0, 18, 0, 14, 14},       // thompson
    {1000, 1, 5, 2500, 100, 1200, 0, 0, 22, 20, 0, 0},       // garand
    {500, 1, 20, 2000, 100, 200, 0, 0, 26, 24, 0, 0},        // bar
    {15, 1, 15, 1000, 250, 1600, 0, 0, 38, 0, 17, 17},       // grenade_pineapple
    {5, 1, 5, 1000, 50, 1200, 0, 0, 30, 0, 0, 0},            // rocket_launcher
    {50, 1, 10, 3000, 0, 1700, 0, 0, 21, 4, 4, 4},           // sniperrifle
    {1000, 1, 5, 3000, 0, 1200, 0, 0, 23, 15, 0, 0},         // snooperscope
    {1000, 10, 300, 3000, 1000, 1000, 0, 0, 33, 8, 0, 0},    // venom_full
    {20, 1, 20, 1000, 100, 1200, 0, 0, 37, 11, 0, 0},        // speargun_co2
    {500, 1, 20, 2000, 100, 200, 0, 0, 28, 5, 0, 0},         // fg42scope
    {500, 1, 20, 2000, 100, 90, 0, 0, 26, 16, 0, 0},         // bar2
    {300, 1, 32, 3100, 100, 110, 700, 300, 19, 0, 25, 25},   // sten
    {3, 1, 1, 1500, 50, 1000, 0, 0, 47, 0, 26, 26},          // medic_syringe
    {1, 0, 1, 3000, 50, 1000, 0, 0, 48, 0, 27, 27},          // ammo
    {1, 0, 1, 3000, 50, 1000, 0, 0, 49, 0, 28, 28},          // arty
    {300, 1, 8, 1500, 100, 400, 0, 0, 24, 2, 0, 0},          // silencer
    {30, 1, 8, 1850, 100, 200, 0, 0, 25, 13, 0, 0},          // akimbo
    {100, 1, 100, 1000, 100, 900, 0, 0, 39, 0, 0, 0},        // cross
    {10, 0, 10, 1000, 250, 1600, 0, 0, 44, 0, 32, 32},       // dynamite
    {10, 1, 10, 1000, 250, 1600, 0, 0, 44, 0, 32, 32},       // dynamite2
    {5, 1, 5, 1000, 50, 1200, 0, 0, 0, 32, 0, 0},            // prox
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 0, 0},               // monster_attack1
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 0, 0},               // monster_attack2
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 0, 0},               // monster_attack3
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 38, 38},             // smoketrail
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 0, 0},               // gauntlet
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 0, 0},               // sniper
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 41, 41},             // mortar
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 0, 0},               // very_big_explosion
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 43, 43},             // medkit
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 44, 44},             // pliers
    {999, 0, 999, 0, 50, 0, 0, 0, 0, 0, 45, 45},             // smoke_grenade
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 46, 46},                  // binoculars
};

constexpr RtcwMpWeaponRow kNoRow{};

}  // namespace

const RtcwMpWeaponRow& rtcw_mp_weapon(int32_t weapon) {
  if (weapon < 0 || weapon >= kRtcwMpWeaponCount) return kNoRow;
  return kRows[weapon];
}

}  // namespace ge::classic
