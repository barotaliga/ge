// THE PLAYER CLI'S FILES COMMANDS: what a game reads and what the player put over it.
//
//   secli files quake                      every source of files, the one that wins first
//   secli files which quake city4_2        which file a texture, a picture or a sound comes from
//   secli files check quake <pack>         what a downloaded pack would do, before it is put in
//   secli files add quake <pack> --yes     the pack put in, as archives of our own making
//   secli files remove quake <name>        the pack taken out again
//
// The rules are the games' own readers' (classic/content/own_pictures.hpp, own_packs.hpp); nothing
// here ranks files by itself. Nothing but what `add` wrote is ever changed or removed.
//
// ge:summary secli files: a game's sources of files, which file wins, packs checked, added, removed
// ge:keywords secli files which check add remove texture-pack charset hud install-pack
// ge:keywords which-file-wins
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_files_test.cpp
#pragma once

#include <vector>

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

std::vector<ge::gamecli::Command> files_commands();
std::vector<ge::gamecli::CommandFlags> files_command_flags();
// Its sentences in the agent's skill (`Spec::notes`).
const char* files_notes();

}  // namespace shooters_edge::cli
