// OUR OWN WEAPONS AND AMMUNITION ON THE FLOOR AND IN OTHER PLAYERS' HANDS (`cr_items se`): the
// light builds in content/models/items (`ge asset`) drawn where Quake's own pickup models are, so
// whatever places the game's places ours: the floor's weapons, the boxes of ammunition and what
// each player carries (vweps.hpp's list). What they must hold is content/models/SPEC.md, how they
// look content/models/STYLE.md; nothing of the game's own models is in them. The weapon in the
// player's own hands is view/weapons.hpp's, built from the same shapes.
//
// - **The file**: one mesh a thing, named after it (`kOwnWeaponNames`), all under one picture,
//   in its builder's metres about its own origin: a weapon's under its grip, a box's in the middle
//   of its foot.
// - **What each stands in for** (`own_weapon_model`), by the path the server lists: the floor's
//   weapons (`progs/g_*.mdl`: the barrel along +x, turning about its middle, over the ground), the
//   boxes (`maps/b_*.bsp`, whose origin is a corner), Quake II's four weapons and two boxes of
//   ours (`models/weapons/g_*`, `models/items/ammo/*`, 15 units over the floor), and the carried
//   weapons (`progs/w_*.mdl`, posed into every frame of the figure that carries them).
// - **The scale**: a weapon's is the figure's own (own_figure.hpp's kOwnUnitsAMetre), so it is as
//   big in the hands as it was built; a box's is the map's, 40 units a metre.
// - **The picture's marks**: what lights itself (a cell's threads) is kOwnGlow, all else plain; the
//   modern look reads the material's pictures beside it instead (`normal`, `surface`, `emissive`).
//
// ge:summary Our own weapons and ammo boxes in the place of Quake's pickups and carried weapons
// ge:keywords own-weapons forge weapon-models cr_items own_weapons own_weapon_model
// ge:keywords floor-weapon
// ge:keywords ammo-box pickup g_rock2 b_shell w_rock carried visible-weapon stand-in items glb
// ge:skill classic original-assets
// ge:test tests/classic_own_weapons_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "assets/model.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/classic/own_picture.hpp"
#include "shooters_edge/classic/vweps.hpp"

namespace ge::classic {

inline constexpr std::array<std::string_view, 16> kOwnWeaponNames = {
    "axe",           "shotgun",          "double_shotgun",  "nailgun",
    "heavy_nailgun", "grenade_launcher", "rocket_launcher", "lightning_gun",
    "shells_small",  "shells_large",     "nails_small",     "nails_large",
    "rockets_small", "rockets_large",    "cells_small",     "cells_large",
};
inline constexpr double kOwnBoxUnitsAMetre = 40;
inline constexpr double kOwnHoverUnits = 12;  // a floor weapon's lowest point over the ground

struct OwnWeapons {
  // By name, one frame each, about its builder's origin: a weapon's barrel along +x, up +z, in the
  // figure's scale; a box in the map's.
  std::map<std::string, morph::Model, std::less<>> models;
  MarkedPicture picture;
  double texels_a_metre = 0;
  // How the picture's surface meets the light, the modern look's (render/morph.hpp's MorphSkin):
  // its relief, its occlusion, roughness and metal, and what of it lights itself. Any may be empty.
  assets::Image normal, surface, emissive;
  float emissive_rgb[3] = {1, 1, 1};
  float rough = 0.5f, metal = 0;
};

// `model` (read with its textures kept) made the set; false with what is wrong with it.
bool make_own_weapons(const assets::Model& model, OwnWeapons* out, std::string* error);
// The set read from the content folder once and kept for the run; null when it does not read
// (`error` set, each time asked).
const OwnWeapons* own_weapons(std::string* error);

// Whoever carries the visible weapons: the figure drawn for the players and its parts; no model
// when there is none to be had. Asked only for a carried weapon.
struct Carrier {
  const morph::Model* figure = nullptr;
  const FigureParts* parts = nullptr;
};

// One of ours by name for a game that says itself where its things go (Quake III Arena's): a
// weapon carried by its grip, which is at the origin; a weapon lying, its middle over the origin
// and its lowest point `low` units up; a box standing at `low`. False: none is named so.
enum class OwnPlace : uint8_t { gripped, lying };
bool own_weapon_named(const OwnWeapons& items, std::string_view name, OwnPlace place, float low,
                      morph::Model& out);

// The model `path` names in the game's files as ours stands in for it (above); false for a name
// none of ours does.
bool own_weapon_model(const OwnWeapons& items, std::string_view path,
                      const std::function<Carrier()>& carrier, morph::Model& out);

}  // namespace ge::classic
