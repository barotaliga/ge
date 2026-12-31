// QUAKE III ARENA'S ITEMS BY ROLE: what each of the game's map items is in the shared item roles
// (item_roles.hpp), and which of its items takes each role, so a map of another game can be
// dressed in Quake III Arena's items and a Quake III Arena map in another game's (classic remix).
//
// The game has one shotgun, so both shotgun roles read and spawn it; its lightning gun is the
// heavy rapid-fire weapon (a stream that must be held on its target), its railgun the beam, its
// plasma gun the energy weapon, the BFG the room clearer. Lightning ammunition feeds the rapid
// role and BFG ammunition the energy role, as the nearest things another game has. The battle
// suit stands for both protections. Health is read by its place in a map, not its points: the
// 5 that goes over the most and the everyday 25 are the small health, the 50 the large one. What
// no other game has a place for is left where it lies
// when the map is Quake III Arena's own and dropped when it is dressed as another's: haste,
// regeneration, flight, the teleporter and the medkit; and Team Arena's kamikaze, its persistent
// powerups (scout, guard, doubler, ammo regen) and its skull cubes. Team Arena's weapons, their
// ammunition and its invulnerability are read, so its maps can be dressed as another game's;
// a map dressed in this game's items gets the base game's.
//
// ge:summary Quake III Arena's items by shared role: what each map item is, what takes each role
// ge:keywords q3 q3-item-roles item-roles remix reads spawns role-table weapon-roles ammo-roles
// ge:keywords kq3reads kq3spawns kq3gameitems
// ge:skill classic shooter
// ge:test tests/classic_q3_item_roles_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include "shooters_edge/classic/item_roles.hpp"

namespace ge::classic {

inline constexpr ItemReading kQ3Reads[] = {
    {"weapon_shotgun", 0, ItemRole::scatter_heavy},
    {"weapon_machinegun", 0, ItemRole::rapid},
    {"weapon_grenadelauncher", 0, ItemRole::lobber},
    {"weapon_rocketlauncher", 0, ItemRole::launcher},
    {"weapon_lightning", 0, ItemRole::rapid_heavy},
    {"weapon_railgun", 0, ItemRole::beam},
    {"weapon_plasmagun", 0, ItemRole::energy},
    {"weapon_bfg", 0, ItemRole::blast},
    {"ammo_shells", 0, ItemRole::ammo_scatter},
    {"ammo_bullets", 0, ItemRole::ammo_rapid},
    {"ammo_lightning", 0, ItemRole::ammo_rapid},
    {"ammo_grenades", 0, ItemRole::ammo_lobber},
    {"ammo_rockets", 0, ItemRole::ammo_explosive},
    {"ammo_slugs", 0, ItemRole::ammo_beam},
    {"ammo_cells", 0, ItemRole::ammo_energy},
    {"ammo_bfg", 0, ItemRole::ammo_energy},
    {"item_health_small", 0, ItemRole::health_small},
    {"item_health", 0, ItemRole::health_small},
    {"item_health_large", 0, ItemRole::health_large},
    {"item_health_mega", 0, ItemRole::health_mega},
    {"item_armor_shard", 0, ItemRole::armour_shard},
    {"item_armor_combat", 0, ItemRole::armour_medium},
    {"item_armor_body", 0, ItemRole::armour_heavy},
    {"item_quad", 0, ItemRole::damage},
    {"item_enviro", 0, ItemRole::protect},
    {"item_invis", 0, ItemRole::stealth},
    // Team Arena's own, found only on its maps: the nailgun's spread of nails is a scatter, the
    // chaingun the heavy rapid weapon, the proximity launcher a lobber; invulnerability, held and
    // set off, is the one powerup no other game's protection is nearer to.
    {"weapon_nailgun", 0, ItemRole::scatter},
    {"weapon_chaingun", 0, ItemRole::rapid_heavy},
    {"weapon_prox_launcher", 0, ItemRole::lobber},
    {"ammo_nails", 0, ItemRole::ammo_scatter},
    {"ammo_belt", 0, ItemRole::ammo_rapid},
    {"ammo_mines", 0, ItemRole::ammo_lobber},
    {"holdable_invulnerability", 0, ItemRole::invulnerable},
};

inline constexpr ItemSpawn kQ3Spawns[] = {
    {ItemRole::scatter, "weapon_shotgun", 0},
    {ItemRole::scatter_heavy, "weapon_shotgun", 0},
    {ItemRole::rapid, "weapon_machinegun", 0},
    {ItemRole::rapid_heavy, "weapon_lightning", 0},
    {ItemRole::lobber, "weapon_grenadelauncher", 0},
    {ItemRole::launcher, "weapon_rocketlauncher", 0},
    {ItemRole::beam, "weapon_railgun", 0},
    {ItemRole::energy, "weapon_plasmagun", 0},
    {ItemRole::blast, "weapon_bfg", 0},
    {ItemRole::ammo_scatter, "ammo_shells", 0},
    {ItemRole::ammo_scatter_large, "ammo_shells", 0},
    {ItemRole::ammo_rapid, "ammo_bullets", 0},
    {ItemRole::ammo_lobber, "ammo_grenades", 0},
    {ItemRole::ammo_explosive, "ammo_rockets", 0},
    {ItemRole::ammo_beam, "ammo_slugs", 0},
    {ItemRole::ammo_energy, "ammo_cells", 0},
    {ItemRole::health_small, "item_health", 0},
    {ItemRole::health_large, "item_health_large", 0},
    {ItemRole::health_mega, "item_health_mega", 0},
    {ItemRole::armour_shard, "item_armor_shard", 0},
    {ItemRole::armour_light, "item_armor_combat", 0},
    {ItemRole::armour_medium, "item_armor_combat", 0},
    {ItemRole::armour_heavy, "item_armor_body", 0},
    {ItemRole::damage, "item_quad", 0},
    {ItemRole::invulnerable, "item_enviro", 0},
    {ItemRole::protect, "item_enviro", 0},
    {ItemRole::stealth, "item_invis", 0},
};

inline constexpr GameItems kQ3GameItems = {"q3", kQ3Reads, kQ3Spawns};

}  // namespace ge::classic
