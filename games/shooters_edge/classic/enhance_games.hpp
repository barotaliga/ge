// EVERY ENHANCED FEATURE AGAINST EVERY CLASSIC GAME (M107a): for each classic-enhance switch
// (enhance_switches.hpp), how far each classic game draws or plays it in the modern look, so a gap
// is a row anyone can read and a test holds the table to the catalog.
//
// - **The games**, in the order a row's `reach` spells them: Quake single player (q1), QuakeWorld
//   (qw), Quake II (q2), Quake III Arena (q3), Return to Castle Wolfenstein (rtcw). A mission pack
//   goes as its base game (Quake's two and Quake II's two as their game, Team Arena as Quake III
//   Arena); a pack's own effects are its row's note.
// - **A cell** is one letter: `W` works as in Quake, `P` partly (the note says what is left), `M`
//   missing (the game never reads the switch), `N` means nothing there (the note says why), `U`
//   not checked yet. The `ce-games` lab measures the cells a world's spot shows (each switch off
//   in turn against quality 10); the effects' and the sound's are read in each game's code.
// - **The rows that close a gap**: M107b-f Quake III Arena, M107g Quake II, M107h Quake single
//   player against QuakeWorld (docs/goals/M107.md).
//
// ge:summary Every classic-enhance switch against every classic game: works, partly, missing
// ge:keywords classicenhance switches matrix every-game m107 game-reach ce-games q1 qw q2 q3 rtcw
// ge:keywords mission-packs team-arena gap
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_games_test.cpp
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace ge::classic {

// The games a row's `reach` spells, in its order.
inline constexpr std::string_view kReachGames[] = {"q1", "qw", "q2", "q3", "rtcw"};
inline constexpr size_t kReachGameCount = std::size(kReachGames);

struct GameReach {
  std::string_view id;     // the switch's (enhance_switches.hpp's kSwitches)
  std::string_view reach;  // a letter a game, kReachGames's order: W, P, M, N or U
  std::string_view note;   // each cell that is not W: `<game>: why` (`q3: no effects of its own`)
};

std::span<const GameReach> game_reach();
// The row of switch `id`; null when none.
const GameReach* find_reach(std::string_view id);
// The letter of game `game` (an id of kReachGames) in `row`; '?' when the game is none of them.
char reach_of(const GameReach& row, std::string_view game);

}  // namespace ge::classic
