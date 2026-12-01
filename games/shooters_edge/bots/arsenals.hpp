// SHOOTER'S EDGE'S BOTS: the plugin's bots (plugins/shooterbots: the fighter, its mind and its
// map) in view of the game's own bot files by their own names, and the game's arsenals they read:
// Quake's and its mission packs' weapons, items, sounds, words and maps (`BotArsenal`).
//
// ge:summary Shooter's Edge's bots: the plugin's in view, and Quake's arsenals
// ge:keywords bot-arsenal first-arsenal make_weapon_row arsenals shooters-edge-bots
// ge:skill bots shooter
// ge:test tests/shooters_edge_q2_nav_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooterbots/bot_arsenal.hpp"

namespace shooters_edge::bots {

using namespace ge::shooterbots;  // NOLINT(google-build-using-namespace): the plugin's bots, by
                                  // their own names, in the game's bot files

// Quake's arsenal (and its maps' book and team words); Quake II's is its module's
// (q2/bots/q2_arsenal.hpp).
const BotArsenal& first_arsenal();
// Scourge of Armagon's: Quake's and the pack's laser cannon, Mjolnir and proximity gun.
const BotArsenal& hipnotic_arsenal();
// Dissolution of Eternity's: Quake's (the blade renumbered) and the pack's lava spikers, multi
// launchers and plasma gun, read off the program's true ammunition.
const BotArsenal& rogue_arsenal();
// The arsenal of the mission pack in game folder `mod` (any case: `hipnotic`, `rogue`), else
// Quake's own.
const BotArsenal& arsenal_for_mod(std::string_view mod);

// A weapon's row as the bots aim and score it (every game's arsenal builds its weapons with it).
BotWeapon make_weapon_row(int32_t bit, int number, const char* name, int ammo, float cost,
                          float shot_speed, float aim_dz, float width, float range, float refire_s,
                          bool stream, bool blast, WeaponCurve curve, float worth, float arms = 1);
// Quake's fire sounds, by its weapon table, and the arc's start where a game plays one.
std::span<const BotFireSound> first_fire_sounds();

}  // namespace shooters_edge::bots
