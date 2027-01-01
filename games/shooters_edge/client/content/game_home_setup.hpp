// THE `se/` FOLDER OF A GAME PLAYED FROM THE PLAYER'S OWN INSTALL, made ready: which installs have
// one this run (classic/content/game_homes.hpp is the list every writer reads), what it starts out
// with, and what the player is told when it cannot be written. Every program calls `use_folders`
// once its data folders are known (data_folders.hpp), and again when they change.
//
// - **Which**: a game whose own folder lies outside the data folder. One that cannot be written
//   (a disc, another user's folder) is played from all the same: what is written for it goes where
//   it would with no folder of its own, and the note says so.
// - **The first time**, the settings as they are are copied in, with the servers known and what
//   older versions left among the game's files (settings, saved games). Nothing is taken from the
//   player's folder or from the data folder, and nothing in `se/` is written over.
//   A server's key and accounts are copied the same way, until `se/` has its own.
// - **The settings**: while that game is played, its `se/settings/config.cfg` is the series' config
//   (client/window/settings.hpp) in place of the data folder's; the other games keep theirs.
//
// ge:summary The se/ folder in a player's own install made ready: which, the first copy, a note
// ge:keywords game-home-setup use_folders settings_files shared_data_of se-folder
// ge:keywords portable moved_place
// ge:skill shooter
// ge:test tests/shooters_edge_game_homes_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/content/data_folders.hpp"

namespace shooters_edge::client {

// The list filled for `folders`, each game's `se/` made. What to tell the player: the games whose
// folder cannot be written, "" none. `placed` as `open_folders` has it.
std::string use_folders(const DataFolders& folders, const std::string& placed);

// The series' configs while the game in `install` is played ("" Shooter's Edge's own).
std::vector<std::filesystem::path> settings_files(const DataFolders& folders,
                                                  const std::string& placed,
                                                  const std::string& install);
// The folder whose `servers/` holds the masters while the game in `install` is played.
std::string shared_data_of(const DataFolders& folders, const std::string& install);

// Where a file of the old folder goes in the new one when a game's own folder changes: what was
// written for the game into `se/` when it goes to the player's own install, and out of it when it
// comes back into the data folder. Empty: each at its own name.
std::function<std::filesystem::path(const std::filesystem::path&)> moved_place(
    const DataFolders& folders, const FolderChange& change);

}  // namespace shooters_edge::client
