// CLASSIC ENHANCE'S GROUP IN A GAME'S PLAYER CLI (engine/cli/game): the commands a game that plays
// the player's own classic packs adds to its `<game>_cli`, the same for every such game:
//
// - `content`: the packs in the install the CLI locates: which game they are, the release they
//   are verified as (by SHA-256) or that they are the player's own unverified copy, the later
//   packs (the full game), and what the local cache already holds for them (its stages).
// - `upscale`: everything of a game upscaled and put into the folder or the one pack the player
//   names, for ezQuake or for a friend (share.hpp). What was upscaled before is taken as it is, and
//   it can be stopped and run again. It says how far it is on stderr.
//
// A game appends `commands()` to its Spec's `commands` and `command_flags()` to its
// `command_flags`.
//
// ge:summary Classic enhance's commands in a game's player CLI: the install's packs and cache
// ge:keywords enhance gamecli player-cli content packs release verified full-game cache
// ge:keywords stages sha256 upscale share export pak pk3 friend ezquake
// ge:skill enhance agent-interface
// ge:test tests/gamecli_cli_test.cpp
#pragma once

#include <vector>

#include "cli/game/gamecli.hpp"

namespace ge::enhance::cli {

std::vector<gamecli::Command> commands();
std::vector<gamecli::CommandFlags> command_flags();

}  // namespace ge::enhance::cli
