// RETURN TO CASTLE WOLFENSTEIN'S ITEMS BY ROLE (classic/item_roles.hpp), for another classic
// game's map played under a match's rules: what lies on the map for each role an item of that game
// has. Only what is laid down is told; no other game plays this game's maps, so nothing is read.
//
// - **Weapons** go by their place in a set, not by how they look: the light rapid-fire gun is the
//   MP40, the one that clears a room the flamethrower.
// - **Ammunition** is the match's own pack, which fills whatever a class carries: a box of one
//   calibre would be nothing to most who find it.
// - **Powerups** have no kin in a match and are dropped.
//
// ge:summary Return to Castle Wolfenstein's items laid down by role on another game's map
// ge:keywords rtcw item-roles remix foreign-map item-spawns weapon armour health
// ge:skill classic shooter
// ge:test tests/rtcw_foreign_map_test.cpp
#pragma once

#include "shooters_edge/classic/item_roles.hpp"

namespace ge::classic {

inline constexpr ItemSpawn kRtcwSpawnsByRole[] = {
    {ItemRole::scatter, "weapon_sten"},
    {ItemRole::scatter_heavy, "weapon_thompson"},
    {ItemRole::rapid, "weapon_mp40"},
    {ItemRole::rapid_heavy, "weapon_venom"},
    {ItemRole::lobber, "ammo_grenades"},
    {ItemRole::launcher, "weapon_panzerfaust"},
    {ItemRole::beam, "weapon_mauserRifle"},
    {ItemRole::energy, "weapon_flamethrower"},
    {ItemRole::blast, "weapon_flamethrower"},
    {ItemRole::ammo_scatter, "weapon_magicammo"},
    {ItemRole::ammo_scatter_large, "weapon_magicammo"},
    {ItemRole::ammo_rapid, "weapon_magicammo"},
    {ItemRole::ammo_lobber, "weapon_magicammo"},
    {ItemRole::ammo_explosive, "weapon_magicammo"},
    {ItemRole::ammo_pack, "weapon_magicammo"},
    {ItemRole::ammo_beam, "weapon_magicammo"},
    {ItemRole::ammo_energy, "weapon_magicammo"},
    {ItemRole::health_small, "item_health_small"},
    {ItemRole::health_large, "item_health"},
    {ItemRole::health_mega, "item_health_large"},
    {ItemRole::armour_shard, "item_armor_head"},
    {ItemRole::armour_light, "item_armor_head"},
    {ItemRole::armour_medium, "item_armor_body"},
    {ItemRole::armour_heavy, "item_armor_body"},
};

inline constexpr GameItems kRtcwGameItems{"rtcw", {}, kRtcwSpawnsByRole};

}  // namespace ge::classic
