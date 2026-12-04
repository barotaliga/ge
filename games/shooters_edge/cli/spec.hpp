// SHOOTER'S EDGE'S PLAYER CLI (`secli`, docs/gamecli.md): the engine's generic
// commands (engine/gamecli) over this game's Spec, classic enhance's group (the install's packs),
// and the rows only this game has:
//
// - THE PLACES are the window's own: the game `fs_basegame` picks and its install
//   `fs_basedir_<id>`, read from the series config (client/installs.hpp) and set over it by
//   `--fs_basegame=<id>` and `--fs_basedir_<id>=<dir>`, the game folder over it (`--game`, else
//   the multiplayer folder when the install has one), the player's settings in `<install>/<game
//   folder>/settings/` (client/settings.hpp) and the masters the install's server lists name.
// - THE PROTOCOL is the classic one (q1/net/qw_browse.hpp): the status query and the masters
//   for the browser, the connectionless remote console.
// - THE WINDOW joins with `+connect <address>` and hosts as HOST GAME's START does: `+sv_port`,
//   the server's lines (`+sv deathmatch 1`, `+sv maxclients <n>`) and `+map`; the dedicated server
//   is `sesv` (q1/net/qw_game.hpp's ServerGame).
// - ITS OWN ROWS: `demos` (the recordings in the game folder) and `demos play <name>`.
//
// ge:summary Shooter's Edge's player CLI: its Spec, places, protocol, launch words and demos
// ge:keywords secli gamecli player-cli spec locate basedir fs-basegame game-folder join host
// ge:keywords demos playdemo recordings mvd
// ge:skill shooter agent-interface
// ge:test tests/gamecli_cli_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "gamecli/gamecli.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace shooters_edge::cli {

// The Spec `secli` runs.
const ge::gamecli::Spec& spec();

// The files of the install the window's settings (or `--fs_basedir_<id>`) name for the game `id`
// (`q1`, `q2`, `q3`), with `--game`'s folder over its base; false with the reason and the next
// step.
bool game_files(const ge::gamecli::Ctx& ctx, std::string_view id,
                ge::classic::content::SearchPath& out, std::string& error);

}  // namespace shooters_edge::cli
