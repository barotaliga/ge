// OUR OWN WEAPONS AND AMMUNITION ON THE FLOOR AND IN OTHER PLAYERS' HANDS (`cr_items se`): the
// light builds in content/models/items and arms (`ge asset`) drawn where Quake's own pickup models
// are, so whatever places the game's places ours: the floor's weapons, the boxes of ammunition,
// what each player carries (vweps.hpp's list) and what the weapons throw (content/models/shots).
// What they must hold is content/models/SPEC.md, how they look content/models/STYLE.md; nothing of
// the game's own models is in them. The weapon in the player's own hands is view/weapons.hpp's,
// built from the same shapes.
//
// - **The files** (`kOwnWeaponFiles`): one mesh a thing, named after it, a file's all under one
//   picture (its SHEET), in its builder's metres about its own origin: a weapon's under its grip, a
//   box's in the middle of its foot, a shot's in its middle, its nose the way it flies. The kinds
//   only a mission pack plays (`kOwnPackFiles`) are read when one is played, so the games without
//   them hold none of their pictures.
// - **What each stands in for** (`own_weapon_model`), by the path the server lists: the floor's
//   weapons (`progs/g_*.mdl`: the barrel along +x, turning about its middle, over the ground), the
//   boxes (`maps/b_*.bsp`, whose origin is a corner), Quake II's four weapons and two boxes of
//   ours (`models/weapons/g_*`, `models/items/ammo/*`, 15 units over the floor), the carried
//   weapons (`progs/w_*.mdl`, posed into every frame of the figure that carries them), and what
//   flies (`progs/missile.mdl`, `models/objects/rocket/*` and their like).
// - **The scale**: a weapon's is the figure's own (own_figure.hpp's kOwnUnitsAMetre), so it is as
//   big in the hands as it was built; a box's is the map's, 40 units a metre; a shot's is larger
//   than life, 56, to be seen coming.
// - **The picture's marks**: what lights itself (a cell's threads) is kOwnGlow, all else plain; the
//   modern look reads the material's pictures beside it instead (`normal`, `surface`, `emissive`).
//
// ge:summary Our own weapons and ammo boxes in the place of Quake's pickups and carried weapons
// ge:keywords own-weapons forge weapon-models cr_items own_weapons own_weapon_model
// ge:keywords floor-weapon
// ge:keywords ammo-box pickup g_rock2 b_shell w_rock carried visible-weapon items arms shots
// ge:keywords projectile missile rocket grenade pipe-bomb nail spike sheet mission-pack armory
// ge:skill classic original-assets
// ge:test tests/classic_own_weapons_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/model.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/classic/own_picture.hpp"
#include "shooters_edge/classic/vweps.hpp"

namespace ge::classic {

inline constexpr std::string_view kOwnFirstNames[] = {
    "axe",           "shotgun",          "double_shotgun",  "nailgun",
    "heavy_nailgun", "grenade_launcher", "rocket_launcher", "lightning_gun",
    "shells_small",  "shells_large",     "nails_small",     "nails_large",
    "rockets_small", "rockets_large",    "cells_small",     "cells_large",
};
inline constexpr std::string_view kOwnMoreNames[] = {
    "pistol",       "machine_gun",  "minigun",     "plasma_rifle",  "railgun",
    "room_clearer", "hand_grenade", "power_saw",   "bullets_small", "bullets_large",
    "slugs_small",  "slugs_large",  "bombs_small", "bombs_large",   "grapple",
};
inline constexpr std::string_view kOwnShotNames[] = {"shot_rocket", "shot_bomb",  "shot_grenade",
                                                     "shot_nail",   "shot_spike", "shot_hook",
                                                     "shot_links"};
// The kinds only a mission pack or a later game plays.
inline constexpr std::string_view kOwnPackNames[] = {
    "mine_launcher",  "planted_charge", "ricochet_gun",    "pulse_cannon",   "heavy_pistol",
    "submachine_gun", "silent_gun",     "automatic_rifle", "scoped_rifle",   "night_rifle",
    "flamethrower",   "iron_grenade",   "mines_small",     "mines_large",    "charges_small",
    "charges_large",  "heavy_small",    "heavy_large",     "rifle_small",    "rifle_large",
    "fuel_small",     "fuel_large",     "pulses_small",    "pulses_large",   "belts_small",
    "belts_large",    "brands_small",   "brands_large",    "clusters_small", "clusters_large",
};
inline constexpr std::string_view kOwnThrownNames[] = {"shot_mine", "shot_charge", "shot_iron"};
// Each file of the set (under content/models) and what lies in it.
struct OwnWeaponFile {
  std::string_view path;
  std::span<const std::string_view> names;
};
inline constexpr OwnWeaponFile kOwnWeaponFiles[] = {
    {"items/items.glb", kOwnFirstNames},
    {"arms/arms.glb", kOwnMoreNames},
    {"shots/shots.glb", kOwnShotNames},
};
inline constexpr OwnWeaponFile kOwnPackFiles[] = {
    {"armory/armory.glb", kOwnPackNames},
    {"thrown/thrown.glb", kOwnThrownNames},
};
inline constexpr double kOwnBoxUnitsAMetre = 40;
inline constexpr double kOwnShotUnitsAMetre = 56;
inline constexpr double kOwnHoverUnits = 12;  // a floor weapon's lowest point over the ground

// One file's picture and what it is made of.
struct OwnSheet {
  MarkedPicture picture;
  double texels_a_metre = 0;
  // How the picture's surface meets the light, the modern look's (render/morph.hpp's MorphSkin):
  // its relief, its occlusion, roughness and metal, and what of it lights itself. Any may be empty.
  assets::Image normal, surface, emissive;
  float emissive_rgb[3] = {1, 1, 1};
  float rough = 0.5f, metal = 0;
};

struct OwnThing {
  // One frame, about its builder's origin: a weapon's barrel (and a shot's nose) along +x, up +z.
  morph::Model model;
  size_t sheet = 0;  // of OwnWeapons::sheets
};

struct OwnWeapons {
  std::map<std::string, OwnThing, std::less<>> things;
  std::vector<OwnSheet> sheets;
};

// `model` (read with its textures kept) added to the set: the things `names`, on a sheet of their
// own; false with what is wrong with it.
bool add_own_weapons(const assets::Model& model, std::span<const std::string_view> names,
                     OwnWeapons* out, std::string* error);
// The set read from the content folder once and kept for the run, `packs` with what only a mission
// pack or a later game plays (kOwnPackFiles), read when first asked for; null when it does not read
// (`error` set, each time asked).
const OwnWeapons* own_weapons(std::string* error, bool packs = false);

// Whoever carries the visible weapons: the figure drawn for the players and its parts; no model
// when there is none to be had. Asked only for a carried weapon.
struct Carrier {
  const morph::Model* figure = nullptr;
  const FigureParts* parts = nullptr;
};

// One of ours by name for a game that says itself where its things go (Quake III Arena's): a
// weapon carried by its grip, which is at the origin; a weapon lying, its middle over the origin
// and its lowest point `low` units up; a box standing at `low`; a shot flying, as it was built.
// False: none is named so. `sheet` is set to its picture's.
enum class OwnPlace : uint8_t { gripped, lying, flying };
bool own_weapon_named(const OwnWeapons& items, std::string_view name, OwnPlace place, float low,
                      morph::Model& out, size_t& sheet);

// The model `path` names in the game's files as ours stands in for it (above), `sheet` its
// picture's; false for a name none of ours does.
bool own_weapon_model(const OwnWeapons& items, std::string_view path,
                      const std::function<Carrier()>& carrier, morph::Model& out, size_t& sheet);

}  // namespace ge::classic
