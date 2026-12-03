// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Quake III Arena's item table's rows (q3_items.hpp): the game's own items, in its own order.
//
// ge:summary Quake III Arena's item table's rows and the lookups by class, kind and tag
// ge:keywords q3 q3-items item-table rows classname lookup holdable
// ge:skill classic shooter
// ge:test tests/classic_q3_move_test.cpp
#include "shooters_edge/q3/defs/q3_items.hpp"

#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace ge::classic {

namespace {

// class, name, kind, tag, quantity, pickup sound, icon, models, more sounds
constexpr Q3Item kItems[] = {
    {},
    {"item_armor_shard",
     "Armor Shard",
     kQ3ItemArmor,
     0,
     5,
     "sound/misc/ar1_pkup.wav",
     "icons/iconr_shard",
     {"models/powerups/armor/shard.md3", "models/powerups/armor/shard_sphere.md3"},
     ""},  // 1
    {"item_armor_combat",
     "Armor",
     kQ3ItemArmor,
     0,
     50,
     "sound/misc/ar2_pkup.wav",
     "icons/iconr_yellow",
     {"models/powerups/armor/armor_yel.md3", ""},
     ""},  // 2
    {"item_armor_body",
     "Heavy Armor",
     kQ3ItemArmor,
     0,
     100,
     "sound/misc/ar2_pkup.wav",
     "icons/iconr_red",
     {"models/powerups/armor/armor_red.md3", ""},
     ""},  // 3
    {"item_health_small",
     "5 Health",
     kQ3ItemHealth,
     0,
     5,
     "sound/items/s_health.wav",
     "icons/iconh_green",
     {"models/powerups/health/small_cross.md3", "models/powerups/health/small_sphere.md3"},
     ""},  // 4
    {"item_health",
     "25 Health",
     kQ3ItemHealth,
     0,
     25,
     "sound/items/n_health.wav",
     "icons/iconh_yellow",
     {"models/powerups/health/medium_cross.md3", "models/powerups/health/medium_sphere.md3"},
     ""},  // 5
    {"item_health_large",
     "50 Health",
     kQ3ItemHealth,
     0,
     50,
     "sound/items/l_health.wav",
     "icons/iconh_red",
     {"models/powerups/health/large_cross.md3", "models/powerups/health/large_sphere.md3"},
     ""},  // 6
    {"item_health_mega",
     "Mega Health",
     kQ3ItemHealth,
     0,
     100,
     "sound/items/m_health.wav",
     "icons/iconh_mega",
     {"models/powerups/health/mega_cross.md3", "models/powerups/health/mega_sphere.md3"},
     ""},  // 7
    {"weapon_gauntlet",
     "Gauntlet",
     kQ3ItemWeapon,
     kQ3Gauntlet,
     0,
     "sound/misc/w_pkup.wav",
     "icons/iconw_gauntlet",
     {"models/weapons2/gauntlet/gauntlet.md3", ""},
     ""},  // 8
    {"weapon_shotgun",
     "Shotgun",
     kQ3ItemWeapon,
     kQ3Shotgun,
     10,
     "sound/misc/w_pkup.wav",
     "icons/iconw_shotgun",
     {"models/weapons2/shotgun/shotgun.md3", ""},
     ""},  // 9
    {"weapon_machinegun",
     "Machinegun",
     kQ3ItemWeapon,
     kQ3Machinegun,
     40,
     "sound/misc/w_pkup.wav",
     "icons/iconw_machinegun",
     {"models/weapons2/machinegun/machinegun.md3", ""},
     ""},  // 10
    {"weapon_grenadelauncher",
     "Grenade Launcher",
     kQ3ItemWeapon,
     kQ3GrenadeLauncher,
     10,
     "sound/misc/w_pkup.wav",
     "icons/iconw_grenade",
     {"models/weapons2/grenadel/grenadel.md3", ""},
     "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"},  // 11
    {"weapon_rocketlauncher",
     "Rocket Launcher",
     kQ3ItemWeapon,
     kQ3RocketLauncher,
     10,
     "sound/misc/w_pkup.wav",
     "icons/iconw_rocket",
     {"models/weapons2/rocketl/rocketl.md3", ""},
     ""},  // 12
    {"weapon_lightning",
     "Lightning Gun",
     kQ3ItemWeapon,
     kQ3LightningGun,
     100,
     "sound/misc/w_pkup.wav",
     "icons/iconw_lightning",
     {"models/weapons2/lightning/lightning.md3", ""},
     ""},  // 13
    {"weapon_railgun",
     "Railgun",
     kQ3ItemWeapon,
     kQ3Railgun,
     10,
     "sound/misc/w_pkup.wav",
     "icons/iconw_railgun",
     {"models/weapons2/railgun/railgun.md3", ""},
     ""},  // 14
    {"weapon_plasmagun",
     "Plasma Gun",
     kQ3ItemWeapon,
     kQ3PlasmaGun,
     50,
     "sound/misc/w_pkup.wav",
     "icons/iconw_plasma",
     {"models/weapons2/plasma/plasma.md3", ""},
     ""},  // 15
    {"weapon_bfg",
     "BFG10K",
     kQ3ItemWeapon,
     kQ3Bfg,
     20,
     "sound/misc/w_pkup.wav",
     "icons/iconw_bfg",
     {"models/weapons2/bfg/bfg.md3", ""},
     ""},  // 16
    {"weapon_grapplinghook",
     "Grappling Hook",
     kQ3ItemWeapon,
     kQ3GrapplingHook,
     0,
     "sound/misc/w_pkup.wav",
     "icons/iconw_grapple",
     {"models/weapons2/grapple/grapple.md3", ""},
     ""},  // 17
    {"ammo_shells",
     "Shells",
     kQ3ItemAmmo,
     kQ3Shotgun,
     10,
     "sound/misc/am_pkup.wav",
     "icons/icona_shotgun",
     {"models/powerups/ammo/shotgunam.md3", ""},
     ""},  // 18
    {"ammo_bullets",
     "Bullets",
     kQ3ItemAmmo,
     kQ3Machinegun,
     50,
     "sound/misc/am_pkup.wav",
     "icons/icona_machinegun",
     {"models/powerups/ammo/machinegunam.md3", ""},
     ""},  // 19
    {"ammo_grenades",
     "Grenades",
     kQ3ItemAmmo,
     kQ3GrenadeLauncher,
     5,
     "sound/misc/am_pkup.wav",
     "icons/icona_grenade",
     {"models/powerups/ammo/grenadeam.md3", ""},
     ""},  // 20
    {"ammo_cells",
     "Cells",
     kQ3ItemAmmo,
     kQ3PlasmaGun,
     30,
     "sound/misc/am_pkup.wav",
     "icons/icona_plasma",
     {"models/powerups/ammo/plasmaam.md3", ""},
     ""},  // 21
    {"ammo_lightning",
     "Lightning",
     kQ3ItemAmmo,
     kQ3LightningGun,
     60,
     "sound/misc/am_pkup.wav",
     "icons/icona_lightning",
     {"models/powerups/ammo/lightningam.md3", ""},
     ""},  // 22
    {"ammo_rockets",
     "Rockets",
     kQ3ItemAmmo,
     kQ3RocketLauncher,
     5,
     "sound/misc/am_pkup.wav",
     "icons/icona_rocket",
     {"models/powerups/ammo/rocketam.md3", ""},
     ""},  // 23
    {"ammo_slugs",
     "Slugs",
     kQ3ItemAmmo,
     kQ3Railgun,
     10,
     "sound/misc/am_pkup.wav",
     "icons/icona_railgun",
     {"models/powerups/ammo/railgunam.md3", ""},
     ""},  // 24
    {"ammo_bfg",
     "Bfg Ammo",
     kQ3ItemAmmo,
     kQ3Bfg,
     15,
     "sound/misc/am_pkup.wav",
     "icons/icona_bfg",
     {"models/powerups/ammo/bfgam.md3", ""},
     ""},  // 25
    {"holdable_teleporter",
     "Personal Teleporter",
     kQ3ItemHoldable,
     kQ3HoldTeleporter,
     60,
     "sound/items/holdable.wav",
     "icons/teleporter",
     {"models/powerups/holdable/teleporter.md3", ""},
     ""},  // 26
    {"holdable_medkit",
     "Medkit",
     kQ3ItemHoldable,
     kQ3HoldMedkit,
     60,
     "sound/items/holdable.wav",
     "icons/medkit",
     {"models/powerups/holdable/medkit.md3", "models/powerups/holdable/medkit_sphere.md3"},
     "sound/items/use_medkit.wav"},  // 27
    {"item_quad",
     "Quad Damage",
     kQ3ItemPowerup,
     kQ3PowerQuad,
     30,
     "sound/items/quaddamage.wav",
     "icons/quad",
     {"models/powerups/instant/quad.md3", "models/powerups/instant/quad_ring.md3"},
     "sound/items/damage2.wav sound/items/damage3.wav"},  // 28
    {"item_enviro",
     "Battle Suit",
     kQ3ItemPowerup,
     kQ3PowerBattleSuit,
     30,
     "sound/items/protect.wav",
     "icons/envirosuit",
     {"models/powerups/instant/enviro.md3", "models/powerups/instant/enviro_ring.md3"},
     "sound/items/airout.wav sound/items/protect3.wav"},  // 29
    {"item_haste",
     "Speed",
     kQ3ItemPowerup,
     kQ3PowerHaste,
     30,
     "sound/items/haste.wav",
     "icons/haste",
     {"models/powerups/instant/haste.md3", "models/powerups/instant/haste_ring.md3"},
     ""},  // 30
    {"item_invis",
     "Invisibility",
     kQ3ItemPowerup,
     kQ3PowerInvisibility,
     30,
     "sound/items/invisibility.wav",
     "icons/invis",
     {"models/powerups/instant/invis.md3", "models/powerups/instant/invis_ring.md3"},
     ""},  // 31
    {"item_regen",
     "Regeneration",
     kQ3ItemPowerup,
     kQ3PowerRegeneration,
     30,
     "sound/items/regeneration.wav",
     "icons/regen",
     {"models/powerups/instant/regen.md3", "models/powerups/instant/regen_ring.md3"},
     "sound/items/regen.wav"},  // 32
    {"item_flight",
     "Flight",
     kQ3ItemPowerup,
     kQ3PowerFlight,
     60,
     "sound/items/flight.wav",
     "icons/flight",
     {"models/powerups/instant/flight.md3", "models/powerups/instant/flight_ring.md3"},
     "sound/items/flight.wav"},  // 33
    {"team_CTF_redflag",
     "Red Flag",
     kQ3ItemTeam,
     kQ3PowerRedFlag,
     0,
     "",
     "icons/iconf_red1",
     {"models/flags/r_flag.md3", ""},
     ""},  // 34
    {"team_CTF_blueflag",
     "Blue Flag",
     kQ3ItemTeam,
     kQ3PowerBlueFlag,
     0,
     "",
     "icons/iconf_blu1",
     {"models/flags/b_flag.md3", ""},
     ""},  // 35
};

}  // namespace

std::span<const Q3Item> q3_items() { return kItems; }

int32_t q3_find_item(std::string_view class_name) {
  for (size_t i = 1; i < std::size(kItems); ++i)
    if (kItems[i].class_name == class_name) return static_cast<int32_t>(i);
  return 0;
}

int32_t q3_find_item(Q3ItemKind kind, int32_t tag) {
  for (size_t i = 1; i < std::size(kItems); ++i)
    if (kItems[i].kind == kind && kItems[i].tag == tag) return static_cast<int32_t>(i);
  return 0;
}

int32_t q3_holdable_of(int32_t item_index) {
  if (item_index <= 0 || item_index >= static_cast<int32_t>(std::size(kItems))) return kQ3HoldNone;
  return kItems[item_index].tag;
}

}  // namespace ge::classic
