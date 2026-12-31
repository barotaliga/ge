// QUAKE'S ARSENALS as its bots read them: Quake's and its mission packs' weapons, items, sounds,
// words and maps (`BotArsenal`); every game's tables share bots/bot_table.hpp.
//
// ge:summary Quake's arsenals: its own and its mission packs' weapons, items, sounds and maps
// ge:keywords bot-arsenal first-arsenal arsenals q1-arsenal first_fire_sounds
// ge:skill bots shooter
// ge:test tests/shooters_edge_q2_nav_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "shooters_edge/bots/bot_table.hpp"

namespace shooters_edge::bots {

// Quake's arsenal (and its maps' book and team words); Quake II's is its module's
// (games/q2/bots/q2_arsenal.hpp).
const BotArsenal& first_arsenal();
// Scourge of Armagon's: Quake's and the pack's laser cannon, Mjolnir and proximity gun.
const BotArsenal& hipnotic_arsenal();
// Dissolution of Eternity's: Quake's (the blade renumbered) and the pack's lava spikers, multi
// launchers and plasma gun, read off the program's true ammunition.
const BotArsenal& rogue_arsenal();
// The arsenal of the mission pack in game folder `mod` (any case: `hipnotic`, `rogue`), else
// Quake's own.
const BotArsenal& arsenal_for_mod(std::string_view mod);

// Quake's fire sounds, by its weapon table, and the arc's start where a game plays one.
std::span<const BotFireSound> first_fire_sounds();

}  // namespace shooters_edge::bots
