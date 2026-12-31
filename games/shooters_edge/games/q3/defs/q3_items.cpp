// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Quake III Arena's item table's rows (q3_items.hpp): the game's own items, in its own order, and
// Team Arena's after them.
//
// ge:summary Quake III Arena's item table's rows and the lookups by class, kind and tag
// ge:keywords q3 q3-items item-table rows classname lookup holdable team-arena
// ge:skill classic shooter
// ge:test tests/classic_q3_move_test.cpp
#include "shooters_edge/games/q3/defs/q3_items.hpp"

#include "shooters_edge/games/q3/defs/q3_defs.hpp"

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
    // Team Arena's own rows from here on.
    {"holdable_kamikaze",
     "Kamikaze",
     kQ3ItemHoldable,
     kQ3HoldKamikaze,
     60,
     "sound/items/holdable.wav",
     "icons/kamikaze",
     {"models/powerups/kamikazi.md3", ""},
     "sound/items/kamikazerespawn.wav"},  // 36
    {"holdable_portal",
     "Portal",
     kQ3ItemHoldable,
     kQ3HoldPortal,
     60,
     "sound/items/holdable.wav",
     "icons/portal",
     {"models/powerups/holdable/porter.md3", ""},
     ""},  // 37
    {"holdable_invulnerability",
     "Invulnerability",
     kQ3ItemHoldable,
     kQ3HoldInvulnerability,
     60,
     "sound/items/holdable.wav",
     "icons/invulnerability",
     {"models/powerups/holdable/invulnerability.md3", ""},
     ""},  // 38
    {"ammo_nails",
     "Nails",
     kQ3ItemAmmo,
     kQ3Nailgun,
     20,
     "sound/misc/am_pkup.wav",
     "icons/icona_nailgun",
     {"models/powerups/ammo/nailgunam.md3", ""},
     ""},  // 39
    {"ammo_mines",
     "Proximity Mines",
     kQ3ItemAmmo,
     kQ3ProxLauncher,
     10,
     "sound/misc/am_pkup.wav",
     "icons/icona_proxlauncher",
     {"models/powerups/ammo/proxmineam.md3", ""},
     ""},  // 40
    {"ammo_belt",
     "Chaingun Belt",
     kQ3ItemAmmo,
     kQ3Chaingun,
     100,
     "sound/misc/am_pkup.wav",
     "icons/icona_chaingun",
     {"models/powerups/ammo/chaingunam.md3", ""},
     ""},  // 41
    {"item_scout",
     "Scout",
     kQ3ItemPersistantPowerup,
     kQ3PowerScout,
     30,
     "sound/items/scout.wav",
     "icons/scout",
     {"models/powerups/scout.md3", ""},
     ""},  // 42
    {"item_guard",
     "Guard",
     kQ3ItemPersistantPowerup,
     kQ3PowerGuard,
     30,
     "sound/items/guard.wav",
     "icons/guard",
     {"models/powerups/guard.md3", ""},
     ""},  // 43
    {"item_doubler",
     "Doubler",
     kQ3ItemPersistantPowerup,
     kQ3PowerDoubler,
     30,
     "sound/items/doubler.wav",
     "icons/doubler",
     {"models/powerups/doubler.md3", ""},
     ""},  // 44
    {"item_ammoregen",
     "Ammo Regen",
     kQ3ItemPersistantPowerup,
     kQ3PowerAmmoRegen,
     30,
     "sound/items/ammoregen.wav",
     "icons/ammo_regen",
     {"models/powerups/ammo.md3", ""},
     ""},  // 45
    {"team_CTF_neutralflag",
     "Neutral Flag",
     kQ3ItemTeam,
     kQ3PowerNeutralFlag,
     0,
     "",
     "icons/iconf_neutral1",
     {"models/flags/n_flag.md3", ""},
     ""},  // 46
    {"item_redcube",
     "Red Cube",
     kQ3ItemTeam,
     0,
     0,
     "sound/misc/am_pkup.wav",
     "icons/iconh_rorb",
     {"models/powerups/orb/r_orb.md3", ""},
     ""},  // 47
    {"item_bluecube",
     "Blue Cube",
     kQ3ItemTeam,
     0,
     0,
     "sound/misc/am_pkup.wav",
     "icons/iconh_borb",
     {"models/powerups/orb/b_orb.md3", ""},
     ""},  // 48
    {"weapon_nailgun",
     "Nailgun",
     kQ3ItemWeapon,
     kQ3Nailgun,
     10,
     "sound/misc/w_pkup.wav",
     "icons/iconw_nailgun",
     {"models/weapons/nailgun/nailgun.md3", ""},
     ""},  // 49
    {"weapon_prox_launcher",
     "Prox Launcher",
     kQ3ItemWeapon,
     kQ3ProxLauncher,
     5,
     "sound/misc/w_pkup.wav",
     "icons/iconw_proxlauncher",
     {"models/weapons/proxmine/proxmine.md3", ""},
     "sound/weapons/proxmine/wstbtick.wav sound/weapons/proxmine/wstbactv.wav "
     "sound/weapons/proxmine/wstbimpl.wav sound/weapons/proxmine/wstbimpm.wav "
     "sound/weapons/proxmine/wstbimpd.wav sound/weapons/proxmine/wstbactv.wav"},  // 50
    {"weapon_chaingun",
     "Chaingun",
     kQ3ItemWeapon,
     kQ3Chaingun,
     80,
     "sound/misc/w_pkup.wav",
     "icons/iconw_chaingun",
     {"models/weapons/vulcan/vulcan.md3", ""},
     "sound/weapons/vulcan/wvulwind.wav"},  // 51
};

// The base game's rows: every row before Team Arena's.
constexpr size_t kBaseRows = 36;
static_assert(kItems[kBaseRows - 1].tag == kQ3PowerBlueFlag,
              "the base game's last row is its blue flag");

}  // namespace

std::span<const Q3Item> q3_items(bool team_arena) {
  return std::span<const Q3Item>(kItems).first(team_arena ? std::size(kItems) : kBaseRows);
}

int32_t q3_find_item(std::string_view class_name, bool team_arena) {
  const std::span<const Q3Item> rows = q3_items(team_arena);
  for (size_t i = 1; i < rows.size(); ++i)
    if (rows[i].class_name == class_name) return static_cast<int32_t>(i);
  return 0;
}

int32_t q3_find_item(Q3ItemKind kind, int32_t tag, bool team_arena) {
  const std::span<const Q3Item> rows = q3_items(team_arena);
  for (size_t i = 1; i < rows.size(); ++i)
    if (rows[i].kind == kind && rows[i].tag == tag) return static_cast<int32_t>(i);
  return 0;
}

int32_t q3_holdable_of(int32_t item_index) {
  if (item_index <= 0 || item_index >= static_cast<int32_t>(std::size(kItems))) return kQ3HoldNone;
  return kItems[item_index].tag;
}

int32_t q3_persistent_of(int32_t item_index) {
  if (item_index <= 0 || item_index >= static_cast<int32_t>(std::size(kItems))) return kQ3PowerNone;
  const Q3Item& item = kItems[item_index];
  return item.kind == kQ3ItemPersistantPowerup ? item.tag : int32_t{kQ3PowerNone};
}

}  // namespace ge::classic
