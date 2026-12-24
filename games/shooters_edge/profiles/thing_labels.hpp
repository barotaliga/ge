// WHAT EACH GAME CALLS ITS THINGS, for the bars, the pickup lines and the death lines of a game
// that wears another's (classic remix's `cr_items`): the name a player reads and the picture that
// game's own bar shows, by the model of the thing (a weapon's in the hand or on the map, a box, an
// armour, a health item).
//
// - **By model**, since that is what every pairing of two games already names: an arsenal's row
//   (`WeaponRow`), a renamed look (`Look`), Quake III Arena's places (`Q3WornItem`). `skin` tells
//   Quake's three armours apart, which share a model.
// - **Lent things** (classic/lent_things.hpp) carry their own `title` and `icon`: pass them as
//   `lent` and they are asked first.
// - **`icon`** is the picture's file in that game's packs with its ending; Quake's, which are kept
//   in one archive, are `gfx.wad/NAME`. Empty: that game shows no picture for the thing.
// - **Ours** (`cr_items se`) have names but no such pictures: `own_title` spells one.
//
// ge:summary The name and bar picture each classic game gives a thing, by the thing's model
// ge:keywords thing-label thing_label own_title cr_items pickup-name bar-icon weapon-icon gfx-wad
// ge:keywords iconw remix-names
// ge:skill classic ui
// ge:test tests/shooters_edge_thing_labels_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"

namespace shooters_edge::profiles {

struct ThingLabel {
  std::string_view name, icon;
  bool operator==(const ThingLabel&) const = default;
};

namespace label_detail {

struct Row {
  std::string_view model;
  ThingLabel label;
  int skin = -1;  // -1: whatever its skin
};

inline constexpr Row kRows[] = {
    // Quake's.
    {"progs/v_axe.mdl", {"Axe", ""}},
    {"progs/v_shot.mdl", {"Shotgun", "gfx.wad/inv_shotgun"}},
    {"progs/v_shot2.mdl", {"Double-barrelled Shotgun", "gfx.wad/inv_sshotgun"}},
    {"progs/g_shot.mdl", {"Double-barrelled Shotgun", "gfx.wad/inv_sshotgun"}},
    {"progs/v_nail.mdl", {"Nailgun", "gfx.wad/inv_nailgun"}},
    {"progs/g_nail.mdl", {"Nailgun", "gfx.wad/inv_nailgun"}},
    {"progs/v_nail2.mdl", {"Super Nailgun", "gfx.wad/inv_snailgun"}},
    {"progs/g_nail2.mdl", {"Super Nailgun", "gfx.wad/inv_snailgun"}},
    {"progs/v_rock.mdl", {"Grenade Launcher", "gfx.wad/inv_rlaunch"}},
    {"progs/g_rock.mdl", {"Grenade Launcher", "gfx.wad/inv_rlaunch"}},
    {"progs/v_rock2.mdl", {"Rocket Launcher", "gfx.wad/inv_srlaunch"}},
    {"progs/g_rock2.mdl", {"Rocket Launcher", "gfx.wad/inv_srlaunch"}},
    {"progs/v_light.mdl", {"Thunderbolt", "gfx.wad/inv_lightng"}},
    {"progs/g_light.mdl", {"Thunderbolt", "gfx.wad/inv_lightng"}},
    {"progs/armor.mdl", {"Green Armor", "gfx.wad/sb_armor1"}, 0},
    {"progs/armor.mdl", {"Yellow Armor", "gfx.wad/sb_armor2"}, 1},
    {"progs/armor.mdl", {"Red Armor", "gfx.wad/sb_armor3"}, 2},
    {"maps/b_shell0.bsp", {"Shells", "gfx.wad/sb_shells"}},
    {"maps/b_shell1.bsp", {"Shells", "gfx.wad/sb_shells"}},
    {"maps/b_nail0.bsp", {"Nails", "gfx.wad/sb_nails"}},
    {"maps/b_nail1.bsp", {"Nails", "gfx.wad/sb_nails"}},
    {"maps/b_rock0.bsp", {"Rockets", "gfx.wad/sb_rocket"}},
    {"maps/b_rock1.bsp", {"Rockets", "gfx.wad/sb_rocket"}},
    {"maps/b_batt0.bsp", {"Cells", "gfx.wad/sb_cells"}},
    {"maps/b_batt1.bsp", {"Cells", "gfx.wad/sb_cells"}},
    {"maps/b_bh10.bsp", {"Health", ""}},
    {"maps/b_bh25.bsp", {"Health", ""}},
    {"maps/b_bh100.bsp", {"Megahealth", ""}},
    {"progs/quaddama.mdl", {"Quad Damage", "gfx.wad/sb_quad"}},
    {"progs/invulner.mdl", {"Pentagram of Protection", "gfx.wad/sb_invuln"}},
    {"progs/suit.mdl", {"Biosuit", "gfx.wad/sb_suit"}},
    {"progs/invisibl.mdl", {"Ring of Shadows", "gfx.wad/sb_invis"}},
    // Quake II's.
    {"models/weapons/v_blast/tris.md2", {"Blaster", "pics/w_blaster.pcx"}},
    {"models/weapons/v_shotg/tris.md2", {"Shotgun", "pics/w_shotgun.pcx"}},
    {"models/weapons/g_shotg/tris.md2", {"Shotgun", "pics/w_shotgun.pcx"}},
    {"models/weapons/v_shotg2/tris.md2", {"Super Shotgun", "pics/w_sshotgun.pcx"}},
    {"models/weapons/g_shotg2/tris.md2", {"Super Shotgun", "pics/w_sshotgun.pcx"}},
    {"models/weapons/v_machn/tris.md2", {"Machinegun", "pics/w_machinegun.pcx"}},
    {"models/weapons/g_machn/tris.md2", {"Machinegun", "pics/w_machinegun.pcx"}},
    {"models/weapons/v_chain/tris.md2", {"Chaingun", "pics/w_chaingun.pcx"}},
    {"models/weapons/g_chain/tris.md2", {"Chaingun", "pics/w_chaingun.pcx"}},
    {"models/weapons/v_launch/tris.md2", {"Grenade Launcher", "pics/w_glauncher.pcx"}},
    {"models/weapons/g_launch/tris.md2", {"Grenade Launcher", "pics/w_glauncher.pcx"}},
    {"models/weapons/v_rocket/tris.md2", {"Rocket Launcher", "pics/w_rlauncher.pcx"}},
    {"models/weapons/g_rocket/tris.md2", {"Rocket Launcher", "pics/w_rlauncher.pcx"}},
    {"models/weapons/v_hyperb/tris.md2", {"HyperBlaster", "pics/w_hyperblaster.pcx"}},
    {"models/weapons/g_hyperb/tris.md2", {"HyperBlaster", "pics/w_hyperblaster.pcx"}},
    {"models/weapons/v_rail/tris.md2", {"Railgun", "pics/w_railgun.pcx"}},
    {"models/weapons/g_rail/tris.md2", {"Railgun", "pics/w_railgun.pcx"}},
    {"models/weapons/v_bfg/tris.md2", {"BFG10K", "pics/w_bfg.pcx"}},
    {"models/weapons/g_bfg/tris.md2", {"BFG10K", "pics/w_bfg.pcx"}},
    {"models/items/armor/shard/tris.md2", {"Armor Shard", "pics/i_jacketarmor.pcx"}},
    {"models/items/armor/jacket/tris.md2", {"Jacket Armor", "pics/i_jacketarmor.pcx"}},
    {"models/items/armor/combat/tris.md2", {"Combat Armor", "pics/i_combatarmor.pcx"}},
    {"models/items/armor/body/tris.md2", {"Body Armor", "pics/i_bodyarmor.pcx"}},
    {"models/items/ammo/shells/medium/tris.md2", {"Shells", "pics/a_shells.pcx"}},
    {"models/items/ammo/bullets/medium/tris.md2", {"Bullets", "pics/a_bullets.pcx"}},
    {"models/items/ammo/grenades/medium/tris.md2", {"Grenades", "pics/a_grenades.pcx"}},
    {"models/items/ammo/rockets/medium/tris.md2", {"Rockets", "pics/a_rockets.pcx"}},
    {"models/items/ammo/cells/medium/tris.md2", {"Cells", "pics/a_cells.pcx"}},
    {"models/items/ammo/slugs/medium/tris.md2", {"Slugs", "pics/a_slugs.pcx"}},
    {"models/items/healing/stimpack/tris.md2", {"Health", "pics/i_health.pcx"}},
    {"models/items/healing/medium/tris.md2", {"Health", "pics/i_health.pcx"}},
    {"models/items/healing/large/tris.md2", {"Health", "pics/i_health.pcx"}},
    {"models/items/mega_h/tris.md2", {"Health", "pics/i_health.pcx"}},
    {"models/items/quaddama/tris.md2", {"Quad Damage", "pics/p_quad.pcx"}},
    {"models/items/invulner/tris.md2", {"Invulnerability", "pics/p_invulnerability.pcx"}},
    {"models/items/enviro/tris.md2", {"Environment Suit", "pics/p_envirosuit.pcx"}},
    // Quake III Arena's: a weapon in the hand is the one that lies on the map.
    {"models/weapons2/gauntlet/gauntlet.md3", {"Gauntlet", "icons/iconw_gauntlet.tga"}},
    {"models/weapons2/machinegun/machinegun.md3", {"Machinegun", "icons/iconw_machinegun.tga"}},
    {"models/weapons2/shotgun/shotgun.md3", {"Shotgun", "icons/iconw_shotgun.tga"}},
    {"models/weapons2/grenadel/grenadel.md3", {"Grenade Launcher", "icons/iconw_grenade.tga"}},
    {"models/weapons2/rocketl/rocketl.md3", {"Rocket Launcher", "icons/iconw_rocket.tga"}},
    {"models/weapons2/lightning/lightning.md3", {"Lightning Gun", "icons/iconw_lightning.tga"}},
    {"models/weapons2/railgun/railgun.md3", {"Railgun", "icons/iconw_railgun.tga"}},
    {"models/weapons2/plasma/plasma.md3", {"Plasma Gun", "icons/iconw_plasma.tga"}},
    {"models/weapons2/bfg/bfg.md3", {"BFG10K", "icons/iconw_bfg.tga"}},
    {"models/powerups/armor/shard.md3", {"Armor Shard", "icons/iconr_shard.tga"}},
    {"models/powerups/armor/armor_yel.md3", {"Armor", "icons/iconr_yellow.tga"}},
    {"models/powerups/armor/armor_red.md3", {"Heavy Armor", "icons/iconr_red.tga"}},
    {"models/powerups/health/small_cross.md3", {"5 Health", "icons/iconh_green.tga"}},
    {"models/powerups/health/medium_cross.md3", {"25 Health", "icons/iconh_yellow.tga"}},
    {"models/powerups/health/large_cross.md3", {"50 Health", "icons/iconh_red.tga"}},
    {"models/powerups/health/mega_cross.md3", {"Mega Health", "icons/iconh_mega.tga"}},
    {"models/powerups/ammo/shotgunam.md3", {"Shells", "icons/icona_shotgun.tga"}},
    {"models/powerups/ammo/machinegunam.md3", {"Bullets", "icons/icona_machinegun.tga"}},
    {"models/powerups/ammo/grenadeam.md3", {"Grenades", "icons/icona_grenade.tga"}},
    {"models/powerups/ammo/plasmaam.md3", {"Cells", "icons/icona_plasma.tga"}},
    {"models/powerups/ammo/lightningam.md3", {"Lightning", "icons/icona_lightning.tga"}},
    {"models/powerups/ammo/rocketam.md3", {"Rockets", "icons/icona_rocket.tga"}},
    {"models/powerups/ammo/railgunam.md3", {"Slugs", "icons/icona_railgun.tga"}},
    {"models/powerups/ammo/bfgam.md3", {"Bfg Ammo", "icons/icona_bfg.tga"}},
    {"models/powerups/instant/quad.md3", {"Quad Damage", "icons/quad.tga"}},
    {"models/powerups/instant/enviro.md3", {"Battle Suit", "icons/envirosuit.tga"}},
};

}  // namespace label_detail

// What its own game calls the thing drawn as `model` (skin `skin`), `lent`'s things first; both
// empty for a model no row has.
constexpr ThingLabel thing_label(std::string_view model, int skin = 0,
                                 const ge::classic::LentThings* lent = nullptr) {
  if (model.empty() || model == "-") return {};
  if (lent != nullptr) {
    for (const ge::classic::LentArm& a : lent->arms)
      if (model == a.held || model == a.lies) return {a.title, a.icon};
    for (const ge::classic::LentAmmo& a : lent->ammo)
      if (model == a.model) return {a.title, a.icon};
    for (const ge::classic::LentArmour& a : lent->armour)
      if (model == a.model) return {a.title, a.icon};
    for (const ge::classic::LentHealth& h : lent->health)
      if (model == h.model) return {h.title, h.icon};
  }
  for (const label_detail::Row& r : label_detail::kRows)
    if (r.model == model && (r.skin < 0 || r.skin == skin)) return r.label;
  return {};
}

// One of ours by its row's name as a player reads it: "double_shotgun" is "Double Shotgun",
// "armour_light" is "Light Armour", "shells_small" is "Shells"; a power has its title in its row.
inline std::string own_title(std::string_view name) {
  if (const ge::classic::OwnPowerRow* power = ge::classic::own_power(name))
    return std::string(power->title);
  std::string out(name);
  for (const std::string_view size : {"_small", "_large"})
    if (name.ends_with(size) && !name.starts_with("health_")) out.resize(out.size() - size.size());
  for (const std::string_view kind : {"armour_", "health_"})
    if (name.starts_with(kind))
      out = std::string(name.substr(kind.size())) + "_" +
            std::string(kind.substr(0, kind.size() - 1));
  bool first = true;
  for (char& c : out) {
    if (c == '_') c = ' ';
    if (first && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    first = c == ' ';
  }
  return out;
}

}  // namespace shooters_edge::profiles
