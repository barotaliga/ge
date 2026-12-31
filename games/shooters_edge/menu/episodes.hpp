// THE HOST PAGE'S EPISODES AND LEVELS: the lists a game's own new-game page picks a map from, by
// episode then level, each with its long name as the page shows it. A game hands its lists over in
// its menu table (`MenuTable::episodes`, main_menu.hpp; Quake's are games/q1/menu/q1_episodes.hpp),
// for the maps the packs hold.
//
// The host page (main_menu.cpp) shows EPISODE and LEVEL over its MAP row and keeps the three
// together: a new episode starts at its first level, a level picked sets the map, a map typed or
// picked that a list holds sets its episode and level.
//
// ge:summary The host page's episode and level lists: the types, and where a map stands in them
// ge:keywords episode level episodes levels new-game host-page mission-pack long-name map-list
// ge:keywords level_of
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::menu {

struct Level {
  std::string_view map;   // the map file's name
  std::string_view name;  // its long name
};

struct Episode {
  std::string_view name;
  std::span<const Level> levels;
};

// Where `map` stands in `episodes`: its episode and level; false when no level is it.
bool level_of(std::span<const Episode> episodes, std::string_view map, int* episode, int* level);

}  // namespace shooters_edge::menu
