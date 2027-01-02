// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the multiplayer item table's rows: data the game's numbering fixes)
//
// Return to Castle Wolfenstein's multiplayer item rows and their lookups (rtcw_mp_items.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer item rows and the lookups by name and tag
// ge:keywords rtcw multiplayer item-table rows classname pickup-name medic-pack ammo-pack objective
// ge:skill classic shooter
// ge:test tests/rtcw_mp_items_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"

namespace ge::classic {

namespace {

// class, pickup name, kind, tag, quantity, ammo of, clip of, by skill,
// pickup sound, icon, ammo icon, models, more sounds
// clang-format off
constexpr RtcwSpItem kRows[] = {
    {"", "", kRtcwItemBad, 0, 0, 0, 0, {0,0,0,0},
     "", "", "", {"", "", ""}, ""},  // 0
    {"item_clipboard", "", kRtcwItemClipboard, 0, 1, 0, 0, {0,0,0,0},
     "", "icons/iconh_small", "", {"models/powerups/clipboard/clipboard.md3", "", ""}, ""},  // 1
    {"item_treasure", "Treasure Item", kRtcwItemTreasure, 0, 5, 0, 0, {0,0,0,0},
     "sound/pickup/treasure/gold.wav", "icons/iconh_small", "", {"models/powerups/treasure/goldbar.md3", "", ""}, ""},  // 2
    {"item_health_small", "Small Health", kRtcwItemHealth, 0, 5, 0, 0, {10,5,5,5},
     "sound/items/n_health.wav", "icons/iconh_small", "", {"models/powerups/health/health_s.md3", "", ""}, ""},  // 3
    {"item_health", "Med Health", kRtcwItemHealth, 0, 25, 0, 0, {50,25,20,15},
     "sound/multiplayer/health_pickup.wav", "icons/iconh_med", "", {"models/multiplayer/medpack/medpack_pickup.md3", "", ""}, ""},  // 4
    {"item_health_large", "Large Health", kRtcwItemHealth, 0, 50, 0, 0, {100,50,50,30},
     "sound/items/n_health.wav", "icons/iconh_large", "", {"models/powerups/health/health_l.md3", "", ""}, ""},  // 5
    {"item_health_turkey", "Hot Meal", kRtcwItemHealth, 0, 15, 0, 0, {50,50,50,40},
     "sound/items/n_health.wav", "icons/iconh_turkey", "", {"models/powerups/health/health_t3.md3", "models/powerups/health/health_t2.md3", "models/powerups/health/health_t1.md3"}, ""},  // 6
    {"item_health_wall", "Health", kRtcwItemHealth, 0, 25, 0, 0, {25,25,25,25},
     "sound/items/n_health.wav", "icons/iconh_wall", "", {"models/powerups/health/health_w.md3", "", ""}, ""},  // 7
    {"item_stamina_stein", "Stamina", kRtcwItemPowerup, kRtcwMpPowerNofatigue, 25, 0, 0, {25,25,25,25},
     "sound/items/n_health.wav", "icons/icons_wall", "", {"models/powerups/instant/stamina_stein.md3", "", ""}, ""},  // 8
    {"item_stamina_brandy", "Stamina", kRtcwItemPowerup, kRtcwMpPowerNofatigue, 25, 0, 0, {25,25,25,25},
     "sound/items/n_health.wav", "icons/iconh_wall", "", {"models/powerups/instant/stamina_brandy2.md3", "models/powerups/instant/stamina_brandy1.md3", ""}, ""},  // 9
    {"item_armor_body", "Flak Jacket", kRtcwItemArmor, 0, 75, 0, 0, {75,75,75,75},
     "sound/pickup/armor/body_pickup.wav", "icons/iconr_body", "", {"models/powerups/armor/armor_body1.md3", "", ""}, ""},  // 10
    {"item_armor_head", "Armored Helmet", kRtcwItemArmor, 0, 25, 0, 0, {25,25,25,25},
     "sound/pickup/armor/head_pickup.wav", "icons/iconr_head", "", {"models/powerups/armor/armor_head1.md3", "", ""}, ""},  // 11
    {"weapon_knife", "Knife", kRtcwItemWeapon, kRtcwMpWeaponKnife, 50, kRtcwMpWeaponKnife, kRtcwMpWeaponKnife, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_knife_1", "icons/ammo2", {"models/multiplayer/knife/knife.md3", "models/multiplayer/knife/v_knife.md3", ""}, ""},  // 12
    {"weapon_knife2", "Other Knife", kRtcwItemWeapon, kRtcwMpWeaponKnife2, 50, kRtcwMpWeaponKnife2, kRtcwMpWeaponKnife2, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_knife2_1", "icons/ammo2", {"models/weapons2/knife2/knife2.md3", "models/weapons2/knife2/v_knife2.md3", ""}, ""},  // 13
    {"weapon_luger", "Luger", kRtcwItemWeapon, kRtcwMpWeaponLuger, 50, kRtcwMpWeaponLuger, kRtcwMpWeaponLuger, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_luger_1", "icons/ammo2", {"models/weapons2/luger/luger.md3", "models/weapons2/luger/v_luger.md3", ""}, ""},  // 14
    {"weapon_mauserRifle", "Mauser Rifle", kRtcwItemWeapon, kRtcwMpWeaponMauser, 50, kRtcwMpWeaponMauser, kRtcwMpWeaponMauser, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_mauser_1", "icons/ammo3", {"models/weapons2/mauser/mauser.md3", "models/weapons2/mauser/v_mauser.md3", "models/multiplayer/mauser/mauser_pickup.md3"}, ""},  // 15
    {"weapon_thompson", "Thompson", kRtcwItemWeapon, kRtcwMpWeaponThompson, 30, kRtcwMpWeaponColt, kRtcwMpWeaponThompson, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_thompson_1", "icons/ammo2", {"models/weapons2/thompson/thompson.md3", "models/weapons2/thompson/v_thompson.md3", ""}, ""},  // 16
    {"weapon_sten", "Sten", kRtcwItemWeapon, kRtcwMpWeaponSten, 30, kRtcwMpWeaponLuger, kRtcwMpWeaponSten, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_sten_1", "icons/ammo2", {"models/weapons2/sten/sten.md3", "models/weapons2/sten/v_sten.md3", ""}, ""},  // 17
    {"weapon_colt", "Colt", kRtcwItemWeapon, kRtcwMpWeaponColt, 50, kRtcwMpWeaponColt, kRtcwMpWeaponColt, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_colt_1", "icons/ammo2", {"models/weapons2/colt/colt.md3", "models/weapons2/colt/v_colt.md3", ""}, ""},  // 18
    {"weapon_mp40", "MP40", kRtcwItemWeapon, kRtcwMpWeaponMp40, 30, kRtcwMpWeaponLuger, kRtcwMpWeaponMp40, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_mp40_1", "icons/ammo2", {"models/weapons2/mp40/mp40.md3", "models/weapons2/mp40/v_mp40.md3", ""}, ""},  // 19
    {"weapon_panzerfaust", "Panzerfaust", kRtcwItemWeapon, kRtcwMpWeaponPanzerfaust, 1, kRtcwMpWeaponPanzerfaust, kRtcwMpWeaponPanzerfaust, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_panzerfaust_1", "icons/ammo6", {"models/weapons2/panzerfaust/pf.md3", "models/weapons2/panzerfaust/v_pf.md3", ""}, ""},  // 20
    {"weapon_grenadelauncher", "Grenade", kRtcwItemWeapon, kRtcwMpWeaponGrenadeLauncher, 6, kRtcwMpWeaponGrenadeLauncher, kRtcwMpWeaponGrenadeLauncher, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_grenade_1", "icons/icona_grenade", {"models/weapons2/grenade/grenade.md3", "models/weapons2/grenade/v_grenade.md3", ""}, "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"},  // 21
    {"weapon_grenadepineapple", "Pineapple", kRtcwItemWeapon, kRtcwMpWeaponGrenadePineapple, 6, kRtcwMpWeaponGrenadePineapple, kRtcwMpWeaponGrenadePineapple, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_pineapple_1", "icons/icona_pineapple", {"models/weapons2/grenade/pineapple.md3", "models/weapons2/grenade/v_pineapple.md3", ""}, "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"},  // 22
    {"weapon_grenadesmoke", "smokeGrenade", kRtcwItemWeapon, kRtcwMpWeaponSmokeGrenade, 50, kRtcwMpWeaponSmokeGrenade, kRtcwMpWeaponSmokeGrenade, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_smokegrenade_1", "icons/ammo2", {"models/multiplayer/smokegrenade/smokegrenade.md3", "models/multiplayer/smokegrenade/v_smokegrenade.md3", ""}, "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"},  // 23
    {"weapon_smoketrail", "smokeTrail", kRtcwItemWeapon, kRtcwMpWeaponSmoketrail, 50, kRtcwMpWeaponSmoketrail, kRtcwMpWeaponSmoketrail, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_smokegrenade_1", "icons/ammo2", {"models/multiplayer/smokegrenade/smokegrenade.md3", "models/multiplayer/smokegrenade/v_smokegrenade.md3", ""}, "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"},  // 24
    {"weapon_medic_heal", "medicheal", kRtcwItemWeapon, kRtcwMpWeaponMedkit, 50, kRtcwMpWeaponMedkit, kRtcwMpWeaponMedkit, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_medheal_1", "icons/ammo2", {"models/multiplayer/medpack/medpack.md3", "models/multiplayer/medpack/v_medpack.md3", ""}, "sound/multiplayer/allies/a-medic3.wav sound/multiplayer/axis/g-medic3.wav sound/multiplayer/allies/a-medic2.wav sound/multiplayer/axis/g-medic2.wav sound/multiplayer/axis/g-medic1.wav sound/multiplayer/allies/a-medic1.wav"},  // 25
    {"weapon_dynamite", "Dynamite Weapon", kRtcwItemWeapon, kRtcwMpWeaponDynamite, 7, kRtcwMpWeaponDynamite, kRtcwMpWeaponDynamite, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_dynamite_1", "icons/ammo9", {"models/multiplayer/dynamite/dynamite_3rd.md3", "models/weapons2/dynamite/v_dynamite.md3", ""}, ""},  // 26
    {"weapon_dynamite2", "Dynamite Weapon", kRtcwItemWeapon, kRtcwMpWeaponDynamite2, 7, kRtcwMpWeaponDynamite, kRtcwMpWeaponDynamite, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_dynamite_1", "icons/ammo9", {"models/weapons2/dynamite/dynamite.md3", "models/weapons2/dynamite/v_dynamite.md3", ""}, ""},  // 27
    {"weapon_venom", "Venom", kRtcwItemWeapon, kRtcwMpWeaponVenom, 700, kRtcwMpWeaponVenom, kRtcwMpWeaponVenom, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_venom_1", "icons/ammo8", {"models/weapons2/venom/venom.md3", "models/weapons2/venom/v_venom.md3", "models/weapons2/venom/pu_venom.md3"}, ""},  // 28
    {"weapon_flamethrower", "Flamethrower", kRtcwItemWeapon, kRtcwMpWeaponFlamethrower, 200, kRtcwMpWeaponFlamethrower, kRtcwMpWeaponFlamethrower, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_flamethrower_1", "icons/ammo10", {"models/weapons2/flamethrower/flamethrower.md3", "models/weapons2/flamethrower/v_flamethrower.md3", "models/weapons2/flamethrower/pu_flamethrower.md3"}, ""},  // 29
    {"weapon_sniperScope", "Sniper Scope", kRtcwItemWeapon, kRtcwMpWeaponSniperrifle, 200, kRtcwMpWeaponMauser, kRtcwMpWeaponMauser, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_mauser_1", "icons/ammo10", {"models/weapons2/mauser/mauser.md3", "models/weapons2/mauser/v_mauser.md3", "models/multiplayer/mauser/mauser_pickup.md3"}, ""},  // 30
    {"weapon_mortar", "nopickup(WP_MORTAR)", kRtcwItemWeapon, kRtcwMpWeaponMortar, 6, kRtcwMpWeaponMortar, kRtcwMpWeaponMortar, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_grenade_1", "icons/icona_grenade", {"models/weapons2/grenade/grenade.md3", "models/weapons2/grenade/v_grenade.md3", ""}, "sound/weapons/mortar/mortarf1.wav"},  // 31
    {"weapon_class_special", "Special", kRtcwItemWeapon, kRtcwMpWeaponPliers, 50, kRtcwMpWeaponPliers, kRtcwMpWeaponPliers, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_pliers_1", "icons/ammo2", {"models/multiplayer/pliers/pliers.md3", "models/multiplayer/pliers/v_pliers.md3", ""}, "sound/multiplayer/allies/a-dynamite_planted.wav sound/multiplayer/axis/g-dynamite_planted.wav sound/multiplayer/allies/a-dynamite_defused.wav sound/multiplayer/axis/g-dynamite_defused.wav"},  // 32
    {"weapon_arty", "Artillery", kRtcwItemWeapon, kRtcwMpWeaponArty, 50, kRtcwMpWeaponArty, kRtcwMpWeaponArty, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_syringe_1", "icons/ammo2", {"models/multiplayer/syringe/syringe.md3", "models/multiplayer/syringe/v_syringe.md3", ""}, "sound/multiplayer/allies/a-firing.wav sound/multiplayer/axis/g-firing.wav sound/multiplayer/allies/a-art_abort.wav sound/multiplayer/axis/g-art_abort.wav"},  // 33
    {"weapon_medic_syringe", "Syringe", kRtcwItemWeapon, kRtcwMpWeaponMedicSyringe, 50, kRtcwMpWeaponMedicSyringe, kRtcwMpWeaponMedicSyringe, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_syringe_1", "icons/ammo2", {"models/multiplayer/syringe/syringe.md3", "models/multiplayer/syringe/v_syringe.md3", ""}, "sound/multiplayer/vo_revive.wav"},  // 34
    {"weapon_magicammo", "Ammo Pack", kRtcwItemWeapon, kRtcwMpWeaponAmmo, 50, kRtcwMpWeaponAmmo, kRtcwMpWeaponAmmo, {0,0,0,0},
     "sound/misc/w_pkup.wav", "icons/iconw_ammopack_1", "icons/ammo2", {"models/multiplayer/ammopack/ammopack.md3", "models/multiplayer/ammopack/v_ammopack.md3", "models/multiplayer/ammopack/ammopack_pickup.md3"}, "sound/multiplayer/allies/a-aborting.wav sound/multiplayer/axis/g-aborting.wav sound/multiplayer/allies/a-affirmative_omw.wav sound/multiplayer/axis/g-affirmative_omw.wav"},  // 35
    {"weapon_binoculars", "Binoculars", kRtcwItemWeapon, kRtcwMpWeaponBinoculars, 50, kRtcwMpWeaponBinoculars, kRtcwMpWeaponBinoculars, {0,0,0,0},
     "sound/misc/w_pkup.wav", "", "", {"", "", ""}, ""},  // 36
    {"ammo_9mm_small", "9mm Rounds", kRtcwItemAmmo, kRtcwMpWeaponLuger, 30, kRtcwMpWeaponLuger, kRtcwMpWeaponLuger, {100,60,45,30},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am9mm_s.md3", "", ""}, ""},  // 37
    {"ammo_9mm", "9mm", kRtcwItemAmmo, kRtcwMpWeaponLuger, 60, kRtcwMpWeaponLuger, kRtcwMpWeaponLuger, {100,60,45,30},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am9mm_m.md3", "", ""}, ""},  // 38
    {"ammo_9mm_large", "9mm Box", kRtcwItemAmmo, kRtcwMpWeaponLuger, 100, kRtcwMpWeaponLuger, kRtcwMpWeaponLuger, {100,60,45,30},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am9mm_l.md3", "", ""}, ""},  // 39
    {"ammo_45cal_small", ".45cal Rounds", kRtcwItemAmmo, kRtcwMpWeaponColt, 20, kRtcwMpWeaponColt, kRtcwMpWeaponColt, {100,60,45,30},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am45cal_s.md3", "", ""}, ""},  // 40
    {"ammo_45cal", ".45cal", kRtcwItemAmmo, kRtcwMpWeaponColt, 60, kRtcwMpWeaponColt, kRtcwMpWeaponColt, {100,60,45,30},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am45cal_m.md3", "", ""}, ""},  // 41
    {"ammo_45cal_large", ".45cal Box", kRtcwItemAmmo, kRtcwMpWeaponColt, 100, kRtcwMpWeaponColt, kRtcwMpWeaponColt, {100,60,45,30},
     "sound/misc/am_pkup.wav", "icons/iconw_luger_1", "", {"models/powerups/ammo/am45cal_l.md3", "", ""}, ""},  // 42
    {"ammo_792mm_small", "7.92mm Rounds", kRtcwItemAmmo, kRtcwMpWeaponMauser, 50, kRtcwMpWeaponMauser, kRtcwMpWeaponMauser, {85,50,35,25},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am792mm_s.md3", "", ""}, ""},  // 43
    {"ammo_792mm", "7.92mm", kRtcwItemAmmo, kRtcwMpWeaponMauser, 10, kRtcwMpWeaponMauser, kRtcwMpWeaponMauser, {10,10,10,10},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am792mm_m.md3", "", ""}, ""},  // 44
    {"ammo_792mm_large", "7.92mm Box", kRtcwItemAmmo, kRtcwMpWeaponMauser, 50, kRtcwMpWeaponMauser, kRtcwMpWeaponMauser, {85,50,35,25},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am792mm_l.md3", "", ""}, ""},  // 45
    {"ammo_30cal_small", ".30cal Rounds", kRtcwItemAmmo, kRtcwMpWeaponGarand, 50, kRtcwMpWeaponGarand, kRtcwMpWeaponGarand, {85,50,35,25},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am30cal_s.md3", "", ""}, ""},  // 46
    {"ammo_30cal", ".30cal", kRtcwItemAmmo, kRtcwMpWeaponGarand, 50, kRtcwMpWeaponGarand, kRtcwMpWeaponGarand, {85,50,35,25},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am30cal_m.md3", "", ""}, ""},  // 47
    {"ammo_30cal_large", ".30cal Box", kRtcwItemAmmo, kRtcwMpWeaponGarand, 50, kRtcwMpWeaponGarand, kRtcwMpWeaponGarand, {85,50,35,25},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am30cal_l.md3", "", ""}, ""},  // 48
    {"ammo_127mm", "12.7mm", kRtcwItemAmmo, kRtcwMpWeaponVenom, 100, kRtcwMpWeaponVenom, kRtcwMpWeaponVenom, {150,100,75,50},
     "sound/misc/am_pkup.wav", "icons/icona_machinegun", "", {"models/powerups/ammo/am127mm.md3", "", ""}, ""},  // 49
    {"ammo_grenades", "Grenades", kRtcwItemAmmo, kRtcwMpWeaponGrenadeLauncher, 5, kRtcwMpWeaponGrenadeLauncher, kRtcwMpWeaponGrenadeLauncher, {10,5,4,3},
     "sound/misc/am_pkup.wav", "icons/icona_grenade", "", {"models/powerups/ammo/amgren_bag.md3", "", ""}, ""},  // 50
    {"ammo_grenades_american", "Pineapples", kRtcwItemAmmo, kRtcwMpWeaponGrenadePineapple, 5, kRtcwMpWeaponGrenadePineapple, kRtcwMpWeaponGrenadePineapple, {10,5,4,3},
     "sound/misc/am_pkup.wav", "icons/icona_pineapple", "", {"models/powerups/ammo/amgren_bag.md3", "", ""}, ""},  // 51
    {"ammo_dynamite", "Dynamite", kRtcwItemAmmo, kRtcwMpWeaponDynamite, 1, kRtcwMpWeaponDynamite, kRtcwMpWeaponDynamite, {1,1,1,1},
     "sound/misc/am_pkup.wav", "icons/icona_dynamite", "", {"models/multiplayer/dynamite/dynamite.md3", "", ""}, ""},  // 52
    {"ammo_cell", "Cell", kRtcwItemAmmo, kRtcwMpWeaponTesla, 500, kRtcwMpWeaponTesla, kRtcwMpWeaponTesla, {150,100,75,50},
     "sound/misc/am_pkup.wav", "icons/icona_cell", "", {"models/powerups/ammo/amcell.md3", "", ""}, ""},  // 53
    {"ammo_fuel", "Fuel", kRtcwItemAmmo, kRtcwMpWeaponFlamethrower, 100, kRtcwMpWeaponFlamethrower, kRtcwMpWeaponFlamethrower, {150,100,75,50},
     "sound/misc/am_pkup.wav", "icons/icona_fuel", "", {"models/powerups/ammo/amfuel.md3", "", ""}, ""},  // 54
    {"ammo_speargun", "Speargun Bolts", kRtcwItemAmmo, kRtcwMpWeaponSpeargun, 10, kRtcwMpWeaponSpeargun, kRtcwMpWeaponSpeargun, {150,100,75,50},
     "sound/misc/am_pkup.wav", "icons/icona_spear", "", {"models/powerups/ammo/amspear.md3", "", ""}, ""},  // 55
    {"ammo_speargun_co2", "C02 Speargun Bolts", kRtcwItemAmmo, kRtcwMpWeaponSpeargunCo2, 10, kRtcwMpWeaponSpeargunCo2, kRtcwMpWeaponSpeargunCo2, {150,100,75,50},
     "sound/misc/am_pkup.wav", "icons/icona_spear", "", {"models/powerups/ammo/amspear.md3", "", ""}, ""},  // 56
    {"ammo_panzerfaust", "Panzerfaust Rockets", kRtcwItemAmmo, kRtcwMpWeaponPanzerfaust, 5, kRtcwMpWeaponPanzerfaust, kRtcwMpWeaponPanzerfaust, {10,5,4,3},
     "sound/misc/am_pkup.wav", "icons/icona_panzerfaust", "", {"models/powerups/ammo/ampf.md3", "", ""}, ""},  // 57
    {"ammo_rockets", "Rockets", kRtcwItemAmmo, kRtcwMpWeaponRocketLauncher, 5, kRtcwMpWeaponRocketLauncher, kRtcwMpWeaponRocketLauncher, {10,5,4,3},
     "sound/misc/am_pkup.wav", "icons/icona_rocket", "", {"models/powerups/ammo/amrocket.md3", "", ""}, ""},  // 58
    {"ammo_charges", "Charges", kRtcwItemAmmo, kRtcwMpWeaponCross, 2, kRtcwMpWeaponCross, kRtcwMpWeaponCross, {4,2,2,1},
     "sound/misc/am_pkup.wav", "icons/icona_charges", "", {"models/powerups/ammo/amcharges.md3", "", ""}, ""},  // 59
    {"ammo_monster_attack1", "MonsterAttack1", kRtcwItemAmmo, kRtcwMpWeaponMonsterAttack1, 60, kRtcwMpWeaponMonsterAttack1, kRtcwMpWeaponMonsterAttack1, {0,0,0,0},
     "", "", "", {"", "", ""}, ""},  // 60
    {"holdable_medkit", "Medkit", kRtcwItemHoldable, 1, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_medkit.wav", "icons/medkit", "", {"models/powerups/holdable/medkit.md3", "models/powerups/holdable/medkit_sphere.md3", ""}, "sound/pickup/holdable/use_medkit.wav"},  // 61
    {"holdable_wine", "1921 Chateau Lafite", kRtcwItemHoldable, 2, 1, 0, 0, {3,0,0,0},
     "sound/pickup/holdable/get_wine.wav", "icons/wine", "", {"models/powerups/holdable/wine.md3", "", ""}, "sound/pickup/holdable/use_wine.wav"},  // 62
    {"holdable_skull", "Skull of Invulnerability", kRtcwItemHoldable, 3, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_skull.wav", "icons/skull", "", {"models/powerups/holdable/skull.md3", "", ""}, "sound/pickup/holdable/use_skull.wav"},  // 63
    {"holdable_p_water", "Breather", kRtcwItemHoldable, 4, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_water.wav", "icons/water", "", {"models/powerups/holdable/water.md3", "", ""}, "sound/pickup/holdable/use_water.wav"},  // 64
    {"holdable_p_elec", "Electric Protection", kRtcwItemHoldable, 5, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_elec.wav", "icons/elec", "", {"models/powerups/holdable/elec.md3", "", ""}, "sound/pickup/holdable/use_elec.wav"},  // 65
    {"holdable_p_fire", "Fire Protection", kRtcwItemHoldable, 6, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_fire.wav", "icons/fire", "", {"models/powerups/holdable/fire.md3", "", ""}, "sound/pickup/holdable/use_fire.wav"},  // 66
    {"holdable_stamina", "Added Stamina", kRtcwItemHoldable, 7, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_stamina.wav", "icons/stamina", "", {"models/powerups/holdable/stamina.md3", "", ""}, "sound/pickup/holdable/use_stamina.wav"},  // 67
    {"holdable_book1", "Venom Tech Manual", kRtcwItemHoldable, 8, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_book1.wav", "icons/icon_vbook", "", {"models/powerups/holdable/venom_book.md3", "", ""}, "sound/pickup/holdable/use_book.wav"},  // 68
    {"holdable_book2", "Project Book", kRtcwItemHoldable, 9, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_book2.wav", "icons/icon_pbook", "", {"models/powerups/holdable/paranormal_book.md3", "", ""}, "sound/pickup/holdable/use_book.wav"},  // 69
    {"holdable_book3", "Dr. Zemph's Journal", kRtcwItemHoldable, 10, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_book3.wav", "icons/icon_zbook", "", {"models/powerups/holdable/zemphr_book.md3", "", ""}, "sound/pickup/holdable/use_book.wav"},  // 70
    {"holdable_11", "11", kRtcwItemHoldable, 11, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_11.wav", "icons/11", "", {"models/powerups/holdable/11.md3", "", ""}, "sound/pickup/holdable/use_11.wav"},  // 71
    {"holdable_12", "12", kRtcwItemHoldable, 12, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_12.wav", "icons/12", "", {"models/powerups/holdable/12.md3", "", ""}, "sound/pickup/holdable/use_12.wav"},  // 72
    {"holdable_13", "13", kRtcwItemHoldable, 13, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_13.wav", "icons/13", "", {"models/powerups/holdable/13.md3", "", ""}, "sound/pickup/holdable/use_13.wav"},  // 73
    {"holdable_14", "14", kRtcwItemHoldable, 14, 1, 0, 0, {0,0,0,0},
     "sound/pickup/holdable/get_14.wav", "icons/14", "", {"models/powerups/holdable/14.md3", "", ""}, "sound/pickup/holdable/use_14.wav"},  // 74
    {"team_CTF_redflag", "Objective", kRtcwItemTeam, kRtcwMpPowerRedflag, 0, 0, 0, {0,0,0,0},
     "", "icons/iconf_red", "", {"models/multiplayer/treasure/treasure.md3", "", ""}, "sound/multiplayer/axis/g-objective_secure.wav sound/multiplayer/allies/a-objective_taken.wav"},  // 75
    {"team_CTF_blueflag", "Blue Flag", kRtcwItemTeam, kRtcwMpPowerBlueflag, 0, 0, 0, {0,0,0,0},
     "", "icons/iconf_blu", "", {"models/multiplayer/treasure/treasure.md3", "", ""}, "sound/multiplayer/allies/a-objective_secure.wav sound/multiplayer/axis/g-objective_taken.wav"},  // 76
    {"key_skull1", "Crystal Skull", kRtcwItemKey, 1, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/skull.wav", "icons/iconk_skull", "", {"models/powerups/keys/skull.md3", "", ""}, "models/keys/key.wav"},  // 77
    {"key_chalice2", "Chalice", kRtcwItemKey, 2, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/chalice.wav", "icons/iconk_chalice", "", {"models/powerups/keys/chalice.md3", "", ""}, "models/keys/key.wav"},  // 78
    {"key_eye3", "Eye of Isis", kRtcwItemKey, 3, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/eye.wav", "icons/iconk_eye", "", {"models/powerups/keys/eye.md3", "", ""}, "models/keys/key.wav"},  // 79
    {"key_radio4", "Field Radio", kRtcwItemKey, 4, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/radio.wav", "icons/iconk_radio", "", {"models/powerups/keys/radio_port.md3", "", ""}, "models/keys/key.wav"},  // 80
    {"key_satchelcharge5", "Satchel Charge", kRtcwItemKey, 5, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/satchelcharge.wav", "icons/iconk_satchel", "", {"models/powerups/keys/satchel_charge.md3", "", ""}, "models/keys/key.wav"},  // 81
    {"key_binocs", "Binoculars", kRtcwItemKey, kRtcwMpKeyBinocs, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/binocs.wav", "icons/key6", "", {"models/powerups/keys/binoculars.md3", "", ""}, "models/keys/key.wav"},  // 82
    {"key_goldbar", "Gold Bars", kRtcwItemKey, 7, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/goldbar.wav", "icons/key7", "", {"models/powerups/keys/goldbar.md3", "", ""}, "models/keys/key.wav"},  // 83
    {"key_key8", "Key 8", kRtcwItemKey, 8, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key8.wav", "icons/key8", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 84
    {"key_key9", "Key 9", kRtcwItemKey, 9, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key9.wav", "icons/key9", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 85
    {"key_key10", "Key 10", kRtcwItemKey, 10, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key10.wav", "icons/key10", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 86
    {"key_key11", "Key 11", kRtcwItemKey, 11, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key11.wav", "icons/key11", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 87
    {"key_key12", "Key 12", kRtcwItemKey, 12, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key12.wav", "icons/key12", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 88
    {"key_key13", "Key 13", kRtcwItemKey, 13, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key13.wav", "icons/key13", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 89
    {"key_key14", "Key 14", kRtcwItemKey, 14, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key14.wav", "icons/key14", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 90
    {"key_key15", "Key 15", kRtcwItemKey, 15, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key15.wav", "icons/key15", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 91
    {"key_key16", "Key 16", kRtcwItemKey, 16, 0, 0, 0, {0,0,0,0},
     "sound/pickup/keys/key16.wav", "icons/key16", "", {"models/powerups/keys/key.md3", "", ""}, "models/keys/key.wav"},  // 92
};
// clang-format on

template <class Match>
int32_t row_where(Match match) {
  const RtcwSpItem* found = std::find_if(std::next(std::begin(kRows)), std::end(kRows), match);
  return found == std::end(kRows) ? 0 : int32_t(found - std::begin(kRows));
}

}  // namespace

std::span<const RtcwSpItem> rtcw_mp_items() { return kRows; }

int32_t rtcw_mp_find_item(std::string_view class_name) {
  return row_where([&](const RtcwSpItem& row) { return row.class_name == class_name; });
}

int32_t rtcw_mp_find_weapon_item(int32_t weapon) {
  return row_where(
      [&](const RtcwSpItem& row) { return row.kind == kRtcwItemWeapon && row.tag == weapon; });
}

std::string_view rtcw_mp_hand_model(int32_t weapon) {
  struct Row {
    int32_t weapon;
    std::string_view model;
  };
  constexpr Row kHands[] = {
      {kRtcwMpWeaponLuger, "models/weapons2/luger/ss_luger.md3"},
      {kRtcwMpWeaponColt, "models/weapons2/colt/ss_colt.md3"},
      {kRtcwMpWeaponMp40, "models/weapons2/mp40/ss_mp40.md3"},
      {kRtcwMpWeaponThompson, "models/weapons2/thompson/ss_thompson.md3"},
      {kRtcwMpWeaponSten, "models/weapons2/sten/ss_sten.md3"},
      {kRtcwMpWeaponMauser, "models/weapons2/mauser/ss_mauser.md3"},
      {kRtcwMpWeaponSniperrifle, "models/weapons2/mauser/ss_mauser.md3"},
      {kRtcwMpWeaponVenom, "models/weapons2/venom/ss_venom.md3"},
      {kRtcwMpWeaponFlamethrower, "models/weapons2/flamethrower/ss_flamethrower.md3"},
      {kRtcwMpWeaponPanzerfaust, "models/multiplayer/panzerfaust/multi_pf.md3"},
      {kRtcwMpWeaponGrenadeLauncher, "models/weapons2/grenade/ss_grenade.md3"},
      {kRtcwMpWeaponGrenadePineapple, "models/weapons2/grenade/ss_pineapple.md3"},
  };
  const Row* const at = std::ranges::find(kHands, weapon, &Row::weapon);
  return at == std::end(kHands) ? std::string_view{} : at->model;
}

}  // namespace ge::classic
