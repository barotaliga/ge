// QUAKE'S EPISODES AND LEVELS: the lists its new-game page picks a map from (menu/episodes.hpp),
// by episode then level, each with its long name as the page shows it. The base game's seven (the
// start map, the four episodes, the final level and the deathmatch arenas) and each mission pack's
// own; which list applies, and which of its episodes, follows the maps the packs hold: the
// shareware packs show the first two, a mission pack's maps its own list. Handed to the menu by
// Quake's table (q1_menu.hpp).
//
// ge:summary Quake's episode and level lists with their long names, and which apply to the packs
// ge:keywords q1 episode level episodes levels new-game host-page mission-pack long-name
// ge:keywords q1_episodes
// ge:skill ui
// ge:test tests/shooters_edge_q1_menu_test.cpp
#pragma once

#include <span>
#include <string>
#include <vector>

#include "shooters_edge/menu/episodes.hpp"

namespace shooters_edge::menu {

// The list that fits `maps` (the names the packs hold): a mission pack's when its first episode's
// map is there, else the base game's; only its episodes whose first level is there. Empty when no
// list fits (another game's maps).
std::vector<Episode> q1_episodes(std::span<const std::string> maps);

}  // namespace shooters_edge::menu
