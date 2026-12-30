// WHERE EACH GAME'S FOLDER IS KEPT: one small file a game in the data folder,
// `<data folder>/games/<id>.cfg`, holding its one setting (`fs_basedir_q1 "<folder>"`), beside the
// masters (`servers/masters/<name>.cfg`), so the window, the player's CLI, the dedicated server
// and the hub all find the games the player set up, and a player can read or copy one alone.
//
// - **Read** (`game_files`): before the series' config (client/settings.hpp) beside it, both when
//   the program looks for its games (`read_base_game`, installs.hpp) and when the configs run, so
//   `cfg_trace fs_basedir_q1` names the file. A line in the series' config still wins: one written
//   by hand, by the CLI or by an older build is the player's latest word.
// - **Written** (`save_game_files`): with the settings, each game whose folder is set or whose file
//   is there, only when it changed. The series' config no longer holds the folders (their layer,
//   `kLayerInstalls`, is left out of it), so a line it had moves here on the first save. A config
//   that save does not write (the game keeps its own) has those lines taken out.
// - **Forgotten** with the rest by `cfg_reset` (`reset_files`); `cfg_reset_game` keeps them.
//
// ge:summary Each game's folder kept in a file of its own in the data folder, for every program
// ge:keywords kept-games games-folder game_files save_game_files reset_files fs_basedir installs
// ge:keywords one-file-per-game selected-games kLayerInstalls
// ge:skill shooter console
// ge:test tests/shooters_edge_kept_games_test.cpp
#pragma once

#include <filesystem>
#include <span>
#include <vector>

#include "console/cvar.hpp"

namespace shooters_edge::client {

// The games' files beside the series' config `series` (`<data folder>/settings/config.cfg`): one
// for each game the content profiles know, there or not, in the profiles' order.
std::vector<std::filesystem::path> game_files(const std::filesystem::path& series);

// Every config of `series` with its games' files before it, in the order they are read.
std::vector<std::filesystem::path> with_game_files(std::span<const std::filesystem::path> series);

// Each game's folder as `cvars` hold it, written to its file beside `series`; with
// `out_of_series`, the lines `series` holds for them taken out of it. False when a file could not
// be written, `*failed` the one.
bool save_game_files(const ge::console::Cvars& cvars, const std::filesystem::path& series,
                     bool out_of_series, std::filesystem::path* failed);

}  // namespace shooters_edge::client
