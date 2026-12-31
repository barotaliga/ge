// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the single player item table's rows: data the game's numbering fixes)
//
// Return to Castle Wolfenstein's single player item rows and their lookups (rtcw_sp_items.hpp).
//
// ge:summary Return to Castle Wolfenstein's single player item rows and the lookups by name and tag
// ge:keywords rtcw rtcw-items item-table rows classname pickup-name lookup
// ge:skill classic shooter
// ge:test tests/rtcw_sp_items_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

#include <cstddef>

namespace ge::classic {

namespace {

// class, pickup name, kind, tag, quantity, ammo of, clip of, by skill,
// pickup sound, icon, ammo icon, models, more sounds
// clang-format off
constexpr RtcwSpItem kItems[] = {
    {"", "", kRtcwItemBad, 0, 0, 0, 0, {0,0,0,0},
     "", "", "", {"", "", ""}, ""},  // 0
    {"item_clipboard", "", kRtcwItemClipboard, 0, 1, 0, 0, {0,0,0,0},
     "sound/pickup/armor/body_pickup.wav", "icons/iconh_small", "", {"models/powerups/clipboard/clipboard.md3", "", ""}, ""},  // 1
    {"item_treasure", "Treasure Item", kRtcwItemTreasure, 0, 5, 0, 0, {0,0,0,0},
     "sound/pickup/treasure/gold.wav", "icons/iconh_small", "", {"models/powerups/treasure/goldbar.md3", "", ""}, ""},  // 2
    {"item_health_small", "Small Health", kRtcwItemHealth, 0, 5, 0, 0, {10,10,5,5},
     "sound/pickup/health/health_pickup.wav", "icons/iconh_small", "", {"models/powerups/health/health_s.md3", "", ""}, ""},  // 3
    {"item_health", "Med Health", kRtcwItemHealth, 0, 25, 0, 0, {25,25,15,15},
     "sound/pickup/health/health_pickup.wav", "icons/iconh_med", "", {"models/powerups/health/health_m.md3", "", ""}, ""},  // 4
    {"item_health_large", "Large Health", kRtcwItemHealth, 0, 50, 0, 0, {50,50,30,20},
     "sound/pickup/health/health_pickup.wav", "icons/iconh_large", "", {"models/powerups/health/health_l.md3", "", ""}, ""},  // 5
    {"item_health_turkey", "Hot Meal", kRtcwItemHealth, 0, 15, 0, 0, {45,35,25,15},
     "sound/pickup/health/hot_pickup.wav", "icons/iconh_turkey", "", {"models/powerups/health/health_t3.md3", "models/powerups/health/health_t2.md3", "models/powerups/health/health_t1.md3"}, ""},  // 6
    {"item_health_breadandmeat", "Cold Meal", kRtcwItemHealth, 0, 10, 0, 0, {30,30,20,15},
     "sound/pickup/health/cold_pickup.wav", "icons/iconh_breadandmeat", "", {"models/powerups/health/health_b3.md3", "models/powerups/health/health_b2.md3", "models/powerups/health/health_b1.md3"}, ""},  // 7
    {"item_health_wall_box", "Health", kRtcwItemHealth, 0, 25, 0, 0, {25,25,25,25},
     "sound/pickup/health/health_pickup.wav", "icons/iconh_wall", "", {"models/powerups/health/health_wallbox2.md3", "models/powerups/health/health_wallbox1.md3", ""}, ""},  // 8
    {"item_health_wall", "Health", kRtcwItemHealth, 0, 25, 0, 0, {25,25,15,15},
     "sound/pickup/health/health_pickup.wav", "icons/iconh_wall", "", {"models/powerups/health/health_w.md3", "", ""}, ""},  // 9
    {"item_stamina_stein", "Stamina", kRtcwItemPowerup, kRtcwPowerNofatigue, 25, 0, 0, {30,25,20,15},
     "sound/pickup/health/stamina_pickup.wav", "icons/icons_stein", "", {"models/powerups/instant/stamina_stein.md3", "", ""}, ""},  // 10
    {"item_stamina_brandy", "Stamina", kRtcwItemPowerup, kRtcwPowerNofatigue, 25, 0, 0, {30,25,20,15},
     "sound/sound/pickup/health/stamina_pickup.wav", "icons/icons_brandy", "", {"models/powerups/instant/stamina_brandy2.md3", "models/powerups/instant/stamina_brandy1.md3", ""}, ""},  // 11
    {"item_armor_body", "Flak Jacket", kRtcwItemArmor, 0, 75, 0, 0, {75,75,75,75},
     "sound/pickup/armor/body_pickup.wav", "icons/iconr_body", "", {"models/powerups/armor/armor_body1.md3", "", ""}, ""},  // 12
    {"item_armor_body_hang", "Flak Jacket", kRtcwItemArmor, 0, 75, 0, 0, {75,75,75,75},
     "sound/pickup/armor/body_pickup.wav", "icons/iconr_bodyh", "", {"models/powerups/armor/armor_body2.md3", "", ""}, ""},  // 13
    {"item_armor_head", "Armored Helmet", kRtcwItemArmor, 0, 25, 0, 0, {25,25,25,25},
     "sound/pickup/armor/head_pickup.wav", "icons/iconr_head", "", {"models/powerups/armor/armor_head1.md3", "", ""}, ""},  // 14
    {"weapon_gauntlet", "Gauntlet", kRtcwItemWeapon, kRtcwWeaponGauntlet, 0, kRtcwWeaponGauntlet, kRtcwWeaponGauntlet, {0,0,0,0},
     "sound/misc/w_pkup.wav", "", "icons/ammo1", {"models/weapons2/gauntlet/gauntlet.md3", "", ""}, ""},  // 15
    {"weapon_knife", "Knife", kRtcwItemWeapon, kRtcwWeaponKnife, 50, kRtcwWeaponKnife, kRtcwWeaponKnife, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_knife_1", "icons/ammo2", {"models/weapons2/knife/knife.md3", "models/weapons2/knife/v_knife.md3", "models/weapons2/knife/pu_knife.md3"}, ""},  // 16
    {"weapon_luger", "Luger", kRtcwItemWeapon, kRtcwWeaponLuger, 50, kRtcwWeaponLuger, kRtcwWeaponLuger, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_luger_1", "icons/ammo2", {"models/weapons2/luger/luger.md3", "models/weapons2/luger/v_luger.md3", "models/weapons2/luger/pu_luger.md3"}, ""},  // 17
    {"weapon_mauserRifle", "Mauser Rifle", kRtcwItemWeapon, kRtcwWeaponMauser, 50, kRtcwWeaponMauser, kRtcwWeaponMauser, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_mauser_1", "icons/ammo3", {"models/weapons2/mauser/mauser.md3", "models/weapons2/mauser/v_mauser.md3", "models/weapons2/mauser/pu_mauser.md3"}, ""},  // 18
    {"weapon_thompson", "Thompson", kRtcwItemWeapon, kRtcwWeaponThompson, 30, kRtcwWeaponColt, kRtcwWeaponThompson, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_thompson_1", "icons/ammo2", {"models/weapons2/thompson/thompson.md3", "models/weapons2/thompson/v_thompson.md3", "models/weapons2/thompson/pu_thompson.md3"}, ""},  // 19
    {"weapon_sten", "Sten", kRtcwItemWeapon, kRtcwWeaponSten, 30, kRtcwWeaponLuger, kRtcwWeaponSten, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_sten_1", "icons/ammo2", {"models/weapons2/sten/sten.md3", "models/weapons2/sten/v_sten.md3", "models/weapons2/sten/pu_sten.md3"}, ""},  // 20
    {"weapon_akimbo", "Dual Colts", kRtcwItemWeapon, kRtcwWeaponAkimbo, 50, kRtcwWeaponColt, kRtcwWeaponAkimbo, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_colt_1", "icons/ammo2", {"models/weapons2/colt2/colt2.md3", "models/weapons2/colt2/v_colt2.md3", "models/weapons2/colt2/pu_colt2.md3"}, ""},  // 21
    {"weapon_colt", "Colt", kRtcwItemWeapon, kRtcwWeaponColt, 50, kRtcwWeaponColt, kRtcwWeaponColt, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_colt_1", "icons/ammo2", {"models/weapons2/colt/colt.md3", "models/weapons2/colt/v_colt.md3", "models/weapons2/colt/pu_colt.md3"}, ""},  // 22
    {"NOT_weapon_garandRifle", "", kRtcwItemWeapon, kRtcwWeaponGarand, 50, kRtcwWeaponGarand, kRtcwWeaponGarand, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_garand_1", "icons/ammo3", {"models/weapons2/garand/garand.md3", "models/weapons2/garand/v_garand.md3", "models/weapons2/garand/pu_garand.md3"}, ""},  // 23
    {"weapon_mp40", "MP40", kRtcwItemWeapon, kRtcwWeaponMp40, 30, kRtcwWeaponLuger, kRtcwWeaponMp40, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_mp40_1", "icons/ammo2", {"models/weapons2/mp40/mp40.md3", "models/weapons2/mp40/v_mp40.md3", "models/weapons2/mp40/pu_mp40.md3"}, ""},  // 24
    {"weapon_fg42", "FG42 Paratroop Rifle", kRtcwItemWeapon, kRtcwWeaponFg42, 10, kRtcwWeaponMauser, kRtcwWeaponFg42, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_fg42_1", "icons/ammo5", {"models/weapons2/fg42/fg42.md3", "models/weapons2/fg42/v_fg42.md3", "models/weapons2/fg42/pu_fg42.md3"}, ""},  // 25
    {"weapon_silencer", "sp5 pistol", kRtcwItemWeapon, kRtcwWeaponSilencer, 10, kRtcwWeaponLuger, kRtcwWeaponLuger, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_silencer_1", "icons/ammo5", {"models/weapons2/silencer/silencer.md3", "models/weapons2/silencer/v_silencer.md3", "models/weapons2/silencer/pu_silencer.md3"}, ""},  // 26
    {"weapon_panzerfaust", "Panzerfaust", kRtcwItemWeapon, kRtcwWeaponPanzerfaust, 1, kRtcwWeaponPanzerfaust, kRtcwWeaponPanzerfaust, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_panzerfaust_1", "icons/ammo6", {"models/weapons2/panzerfaust/pf.md3", "models/weapons2/panzerfaust/v_pf.md3", "models/weapons2/panzerfaust/pu_pf.md3"}, ""},  // 27
    {"weapon_grenadelauncher", "Grenade", kRtcwItemWeapon, kRtcwWeaponGrenadeLauncher, 6, kRtcwWeaponGrenadeLauncher, kRtcwWeaponGrenadeLauncher, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_grenade_1", "icons/icona_grenade", {"models/weapons2/grenade/grenade.md3", "models/weapons2/grenade/v_grenade.md3", "models/weapons2/grenade/pu_grenade.md3"}, "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"},  // 28
    {"weapon_grenadepineapple", "Pineapple", kRtcwItemWeapon, kRtcwWeaponGrenadePineapple, 6, kRtcwWeaponGrenadePineapple, kRtcwWeaponGrenadePineapple, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_pineapple_1", "icons/icona_pineapple", {"models/weapons2/grenade/pineapple.md3", "models/weapons2/grenade/v_pineapple.md3", "models/weapons2/grenade/pu_pineapple.md3"}, "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"},  // 29
    {"weapon_dynamite", "Dynamite Weapon", kRtcwItemWeapon, kRtcwWeaponDynamite, 7, kRtcwWeaponDynamite, kRtcwWeaponDynamite, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_dynamite_1", "icons/ammo9", {"models/weapons2/dynamite/dynamite.md3", "models/weapons2/dynamite/v_dynamite.md3", "models/weapons2/dynamite/pu_dynamite.md3"}, ""},  // 30
    {"weapon_venom", "Venom", kRtcwItemWeapon, kRtcwWeaponVenom, 700, kRtcwWeaponVenom, kRtcwWeaponVenom, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_venom_1", "icons/ammo8", {"models/weapons2/venom/venom.md3", "models/weapons2/venom/v_venom.md3", "models/weapons2/venom/pu_venom.md3"}, ""},  // 31
    {"weapon_flamethrower", "Flamethrower", kRtcwItemWeapon, kRtcwWeaponFlamethrower, 200, kRtcwWeaponFlamethrower, kRtcwWeaponFlamethrower, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_flamethrower_1", "icons/ammo10", {"models/weapons2/flamethrower/flamethrower.md3", "models/weapons2/flamethrower/v_flamethrower.md3", "models/weapons2/flamethrower/pu_flamethrower.md3"}, ""},  // 32
    {"weapon_tesla", "Tesla Gun", kRtcwItemWeapon, kRtcwWeaponTesla, 200, kRtcwWeaponTesla, kRtcwWeaponTesla, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_tesla_1", "icons/ammo10", {"models/weapons2/tesla/tesla.md3", "models/weapons2/tesla/v_tesla.md3", "models/weapons2/tesla/pu_tesla.md3"}, ""},  // 33
    {"weapon_sniperScope", "Sniper Scope", kRtcwItemWeapon, kRtcwWeaponSniperrifle, 200, kRtcwWeaponMauser, kRtcwWeaponMauser, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_mauser_1", "icons/ammo10", {"models/weapons2/mauser/mauser.md3", "models/weapons2/mauser/v_mauser.md3", "models/weapons2/mauser/pu_mauser_scope.md3"}, ""},  // 34
    {"weapon_snooperrifle", "Snooper Rifle", kRtcwItemWeapon, kRtcwWeaponSnooperscope, 20, kRtcwWeaponGarand, kRtcwWeaponGarand, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_garand_1", "icons/ammo10", {"models/weapons2/garand/garand.md3", "models/weapons2/garand/v_garand.md3", "models/weapons2/garand/pu_garand.md3"}, ""},  // 35
    {"weapon_fg42scope", "FG42 Scope", kRtcwItemWeapon, kRtcwWeaponFg42scope, 0, kRtcwWeaponMauser, kRtcwWeaponFg42, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_fg42_1", "icons/ammo5", {"models/weapons2/fg42/fg42.md3", "models/weapons2/fg42/v_fg42.md3", "models/weapons2/fg42/pu_fg42.md3"}, ""},  // 36
    {"weapon_monster_attack1", "MonsterAttack1", kRtcwItemWeapon, kRtcwWeaponMonsterAttack1, 100, kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack1, {0,0,0,0},
     "", "", "", {"", "", ""}, ""},  // 37
    {"weapon_monster_attack2", "MonsterAttack2", kRtcwItemWeapon, kRtcwWeaponMonsterAttack2, 100, kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack2, {0,0,0,0},
     "", "", "", {"", "", ""}, ""},  // 38
    {"weapon_monster_attack3", "MonsterAttack3", kRtcwItemWeapon, kRtcwWeaponMonsterAttack3, 100, kRtcwWeaponMonsterAttack3, kRtcwWeaponMonsterAttack3, {0,0,0,0},
     "", "", "", {"", "", ""}, ""},  // 39
    {"weapon_mortar", "nopickup(WP_MORTAR)", kRtcwItemWeapon, kRtcwWeaponMortar, 6, kRtcwWeaponMortar, kRtcwWeaponMortar, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_grenade_1", "icons/icona_grenade", {"models/weapons2/grenade/grenade.md3", "models/weapons2/grenade/v_grenade.md3", "models/weapons2/grenade/pu_grenade.md3"}, "sound/weapons/mortar/mortarf1.wav"},  // 40
    {"ammo_9mm_small", "9mm Rounds", kRtcwItemAmmo, kRtcwWeaponLuger, 30, kRtcwWeaponLuger, kRtcwWeaponLuger, {32,24,16,16},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am9mm_s.md3", "", ""}, ""},  // 41
    {"ammo_9mm", "9mm", kRtcwItemAmmo, kRtcwWeaponLuger, 60, kRtcwWeaponLuger, kRtcwWeaponLuger, {64,48,32,32},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am9mm_m.md3", "", ""}, ""},  // 42
    {"ammo_9mm_large", "9mm Box", kRtcwItemAmmo, kRtcwWeaponLuger, 100, kRtcwWeaponLuger, kRtcwWeaponLuger, {96,64,48,48},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am9mm_l.md3", "", ""}, ""},  // 43
    {"ammo_45cal_small", ".45cal Rounds", kRtcwItemAmmo, kRtcwWeaponColt, 20, kRtcwWeaponColt, kRtcwWeaponColt, {30,20,15,15},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am45cal_s.md3", "", ""}, ""},  // 44
    {"ammo_45cal", ".45cal", kRtcwItemAmmo, kRtcwWeaponColt, 60, kRtcwWeaponColt, kRtcwWeaponColt, {60,45,30,30},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am45cal_m.md3", "", ""}, ""},  // 45
    {"ammo_45cal_large", ".45cal Box", kRtcwItemAmmo, kRtcwWeaponColt, 100, kRtcwWeaponColt, kRtcwWeaponColt, {90,60,45,45},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am45cal_l.md3", "", ""}, ""},  // 46
    {"ammo_792mm_small", "7.92mm Rounds", kRtcwItemAmmo, kRtcwWeaponMauser, 50, kRtcwWeaponMauser, kRtcwWeaponMauser, {16,12,8,8},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am792mm_s.md3", "", ""}, ""},  // 47
    {"ammo_792mm", "7.92mm", kRtcwItemAmmo, kRtcwWeaponMauser, 10, kRtcwWeaponMauser, kRtcwWeaponMauser, {32,24,16,16},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am792mm_m.md3", "", ""}, ""},  // 48
    {"ammo_792mm_large", "7.92mm Box", kRtcwItemAmmo, kRtcwWeaponMauser, 50, kRtcwWeaponMauser, kRtcwWeaponMauser, {48,32,24,24},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am792mm_l.md3", "", ""}, ""},  // 49
    {"ammo_30cal_small", ".30cal Rounds", kRtcwItemAmmo, kRtcwWeaponGarand, 50, kRtcwWeaponGarand, kRtcwWeaponGarand, {5,2,2,2},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am30cal_s.md3", "", ""}, ""},  // 50
    {"ammo_30cal", ".30cal", kRtcwItemAmmo, kRtcwWeaponGarand, 50, kRtcwWeaponGarand, kRtcwWeaponGarand, {5,5,5,5},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am30cal_m.md3", "", ""}, ""},  // 51
    {"ammo_30cal_large", ".30cal Box", kRtcwItemAmmo, kRtcwWeaponGarand, 50, kRtcwWeaponGarand, kRtcwWeaponGarand, {10,10,10,5},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am30cal_l.md3", "", ""}, ""},  // 52
    {"ammo_127mm", "12.7mm", kRtcwItemAmmo, kRtcwWeaponVenom, 100, kRtcwWeaponVenom, kRtcwWeaponVenom, {100,75,50,50},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am127mm.md3", "", ""}, ""},  // 53
    {"ammo_grenades", "Grenades", kRtcwItemAmmo, kRtcwWeaponGrenadeLauncher, 5, kRtcwWeaponGrenadeLauncher, kRtcwWeaponGrenadeLauncher, {5,4,3,3},
     "sound/misc/am_pkup.wav", "icons/icona_grenade", "", {"models/powerups/ammo/amgren_bag.md3", "", ""}, ""},  // 54
    {"ammo_grenades_american", "Pineapples", kRtcwItemAmmo, kRtcwWeaponGrenadePineapple, 5, kRtcwWeaponGrenadePineapple, kRtcwWeaponGrenadePineapple, {5,4,3,3},
     "sound/misc/am_pkup.wav", "icons/icona_pineapple", "", {"models/powerups/ammo/amgrenus_bag.md3", "", ""}, ""},  // 55
    {"ammo_dynamite", "Dynamite", kRtcwItemAmmo, kRtcwWeaponDynamite, 1, kRtcwWeaponDynamite, kRtcwWeaponDynamite, {1,1,1,1},
     "sound/misc/am_pkup.wav", "icons/icona_dynamite", "", {"models/powerups/ammo/dynamite.md3", "", ""}, ""},  // 56
    {"ammo_cell", "Cell", kRtcwItemAmmo, kRtcwWeaponTesla, 500, kRtcwWeaponTesla, kRtcwWeaponTesla, {100,75,50,50},
     "sound/misc/am_pkup.wav", "icons/icona_cell", "", {"models/powerups/ammo/amcell.md3", "", ""}, ""},  // 57
    {"ammo_fuel", "Fuel", kRtcwItemAmmo, kRtcwWeaponFlamethrower, 100, kRtcwWeaponFlamethrower, kRtcwWeaponFlamethrower, {100,75,50,50},
     "sound/misc/am_pkup.wav", "icons/icona_fuel", "", {"models/powerups/ammo/amfuel.md3", "", ""}, ""},  // 58
    {"ammo_panzerfaust", "Panzerfaust Rockets", kRtcwItemAmmo, kRtcwWeaponPanzerfaust, 5, kRtcwWeaponPanzerfaust, kRtcwWeaponPanzerfaust, {4,3,2,2},
     "sound/misc/am_pkup.wav", "icons/icona_panzerfaust", "", {"models/powerups/ammo/ampf.md3", "", ""}, ""},  // 59
    {"ammo_monster_attack1", "MonsterAttack1", kRtcwItemAmmo, kRtcwWeaponMonsterAttack1, 60, kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack1, {0,0,0,0},
     "", "", "", {"", "", ""}, ""},  // 60
    {"holdable_wine", "1921 Chateau Lafite", kRtcwItemHoldable, kRtcwHoldWine, 1, 0, 0, {3,0,0,0},
     "sound/pickup/holdable/get_wine.wav", "icons/wine", "", {"models/powerups/holdable/wine.md3", "", ""}, "sound/pickup/holdable/use_wine.wav"},  // 61
    {"holdable_stamina", "Added Stamina", kRtcwItemHoldable, kRtcwHoldStamina, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_stamina.wav", "icons/stamina", "", {"models/powerups/holdable/stamina.md3", "", ""}, "sound/pickup/holdable/use_stamina.wav"},  // 62
    {"holdable_book1", "Venom Tech Manual", kRtcwItemHoldable, kRtcwHoldBook1, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_book1.wav", "icons/icon_vbook", "", {"models/powerups/holdable/venom_book.md3", "", ""}, "sound/pickup/holdable/use_book.wav"},  // 63
    {"holdable_book2", "Project Book", kRtcwItemHoldable, kRtcwHoldBook2, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_book2.wav", "icons/icon_pbook", "", {"models/powerups/holdable/paranormal_book.md3", "", ""}, "sound/pickup/holdable/use_book.wav"},  // 64
    {"holdable_book3", "Dr. Zemph's Journal", kRtcwItemHoldable, kRtcwHoldBook3, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_book3.wav", "icons/icon_zbook", "", {"models/powerups/holdable/zemphr_book.md3", "", ""}, "sound/pickup/holdable/use_book.wav"},  // 65
    {"team_CTF_redflag", "Red Flag", kRtcwItemTeam, kRtcwPowerRedflag, 0, 0, 0, {0,0,0,0},
     "sound/teamplay/flagtk_red.wav", "icons/iconf_red", "", {"models/flags/r_flag.md3", "", ""}, "sound/teamplay/flagcap_red.wav sound/teamplay/flagtk_red.wav sound/teamplay/flagret_red.wav"},  // 66
    {"team_CTF_blueflag", "Blue Flag", kRtcwItemTeam, kRtcwPowerBlueflag, 0, 0, 0, {0,0,0,0},
     "sound/teamplay/flagtk_blu.wav", "icons/iconf_blu", "", {"models/flags/b_flag.md3", "", ""}, "sound/teamplay/flagcap_blu.wav sound/teamplay/flagtk_blu.wav sound/teamplay/flagret_blu.wav"},  // 67
    {"key_binocs", "Binoculars", kRtcwItemKey, kRtcwKeyBinocs, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/binocs.wav", "icons/binocs", "", {"models/powerups/keys/binoculars.md3", "", ""}, "models/keys/key.wav"},  // 68
};
// clang-format on

bool same_letters(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    if (lower(a[i]) != lower(b[i])) {
      return false;
    }
  }
  return true;
}

template <class Match>
int32_t first_row(Match match) {
  for (std::size_t i = 1; i < std::size(kItems); ++i) {
    if (match(kItems[i])) {
      return static_cast<int32_t>(i);
    }
  }
  return 0;
}

}  // namespace

std::span<const RtcwSpItem> rtcw_sp_items() { return kItems; }

int32_t rtcw_sp_find_item(std::string_view class_name) {
  return first_row([&](const RtcwSpItem& it) { return it.class_name == class_name; });
}

int32_t rtcw_sp_find_item_by_pickup(std::string_view name) {
  return first_row([&](const RtcwSpItem& it) { return same_letters(it.pickup_name, name); });
}

int32_t rtcw_sp_find_item_by_name(std::string_view name) {
  // each row is tried by its pickup name, then by its class, before the next row
  return first_row([&](const RtcwSpItem& it) {
    return same_letters(it.pickup_name, name) || same_letters(it.class_name, name);
  });
}

int32_t rtcw_sp_find_weapon_item(int32_t weapon) {
  int32_t found = 0;
  for (std::size_t i = 1; i < std::size(kItems); ++i) {
    if (kItems[i].kind == kRtcwItemWeapon && kItems[i].tag == weapon) {
      found = static_cast<int32_t>(i);
    }
  }
  return found;
}

int32_t rtcw_sp_ammo_slot(int32_t weapon) {
  return rtcw_sp_items()[static_cast<size_t>(rtcw_sp_find_weapon_item(weapon))].ammo_of;
}

int32_t rtcw_sp_clip_slot(int32_t weapon) {
  return rtcw_sp_items()[static_cast<size_t>(rtcw_sp_find_weapon_item(weapon))].clip_of;
}

int32_t rtcw_sp_find_power_item(int32_t power) {
  return first_row([&](const RtcwSpItem& it) {
    return (it.kind == kRtcwItemPowerup || it.kind == kRtcwItemTeam) && it.tag == power;
  });
}

int32_t rtcw_sp_find_holdable_item(int32_t holdable) {
  return first_row(
      [&](const RtcwSpItem& it) { return it.kind == kRtcwItemHoldable && it.tag == holdable; });
}

int32_t rtcw_sp_find_key_item(int32_t key) {
  return first_row([&](const RtcwSpItem& it) { return it.kind == kRtcwItemKey && it.tag == key; });
}

int32_t rtcw_sp_find_ammo_item(int32_t weapon) {
  return first_row(
      [&](const RtcwSpItem& it) { return it.kind == kRtcwItemAmmo && it.ammo_of == weapon; });
}

}  // namespace ge::classic
