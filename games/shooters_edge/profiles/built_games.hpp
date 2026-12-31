// THE GAMES THIS BUILD PLAYS: SE_GAMES at configure time ("q1,q2,q3" when it is not set), handed to
// every target as SE_BUILT_GAMES by shooters_edge_switches. A build of one game is that game's own
// client: SELECT GAME is gone from the menu (menu/main_menu.cpp's build_menu) and the window
// starts it at once, taking in the install of it found where it was started or placed
// (client/window/main.cpp, client/content/install_search.hpp), so it can be dropped into the game's
// folder.
//
// ge:summary The games this build plays (SE_GAMES), and whether it is one game's own client
// ge:keywords se_games se_built built-games one-game single-game select-game dropped-in game-folder
// ge:skill shooter
// ge:test tests/shooters_edge_built_games_test.cpp
#pragma once

#include <string_view>

#ifndef SE_BUILT_GAMES
#define SE_BUILT_GAMES "q1,q2,q3"
#endif

// SE_BUILT_Q1, SE_BUILT_Q2, SE_BUILT_Q3: 1 when that game's defs/ are in this build, 0 when not
// (ge_classic sets them; every one is 1 while SE_GAMES_STRICT is off). A remix row of a game, and
// whatever reads that game's defs from shared code, sits under `#if SE_BUILT_<ID>`, so a build
// without the game carries no remix of it.
#if !defined(SE_BUILT_Q1) || !defined(SE_BUILT_Q2) || !defined(SE_BUILT_Q3)
#error \
    "SE_BUILT_Q1/Q2/Q3 unset: link ge_classic, which sets them (games/shooters_edge/classic/CMakeLists.txt)"
#endif

namespace shooters_edge::profiles {

// The ids of the games built, ',' between ("q1,q2,q3").
inline constexpr std::string_view kBuiltGames = SE_BUILT_GAMES;

// Whether the games `built` (as kBuiltGames) are one game.
constexpr bool one_game(std::string_view built) {
  return !built.empty() && built.find(',') == std::string_view::npos;
}
// That one game's id, "" when `built` holds more than one.
constexpr std::string_view only_game(std::string_view built) {
  return one_game(built) ? built : std::string_view{};
}

// The home game of `built`: its first id, the game the window and the tools use until a choice of
// game is made.
constexpr std::string_view home_of(std::string_view built) {
  return built.substr(0, built.find(','));
}

// Whether `id` is one of the games `built` (as kBuiltGames) names.
constexpr bool names_game(std::string_view built, std::string_view id) {
  while (!built.empty()) {
    const size_t comma = built.find(',');
    if (built.substr(0, comma) == id) return true;
    if (comma == std::string_view::npos) break;
    built.remove_prefix(comma + 1);
  }
  return false;
}

// This build's.
constexpr bool one_game_build() { return one_game(kBuiltGames); }
constexpr std::string_view home_built_game() { return home_of(kBuiltGames); }
constexpr bool built_game(std::string_view id) { return names_game(kBuiltGames, id); }
constexpr std::string_view only_built_game() { return only_game(kBuiltGames); }

}  // namespace shooters_edge::profiles
