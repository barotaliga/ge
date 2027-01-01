// `secli games`, `games find` and `games add`: the player's games listed, looked for on a disk and
// checked (classic/content/find_games.hpp), and added to the ones SELECT GAME lists. Finding only
// reads; adding says what it would copy until `--yes`, and never touches a game already added.
//
// ge:summary The player CLI's games: the ones added, a folder searched for more, and adding them
// ge:keywords secli games find add game-finder search-folder verify missing damaged select-game
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_games_test.cpp
#pragma once

#include <vector>

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

std::vector<ge::gamecli::Command> games_commands();
std::vector<ge::gamecli::CommandFlags> games_command_flags();
// Its sentences in the agent's skill (`Spec::notes`).
const char* games_notes();

}  // namespace shooters_edge::cli
