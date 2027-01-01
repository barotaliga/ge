// WHERE THE GAME'S DATA IS KEPT, when the player wants it somewhere of their own.
//
// THE FOLDERS. Shooter's Edge's data folder (`fs_data`) holds the settings every game shares
// (`settings/`), Shooter's Edge's own files (`se/`) and a folder for each game taken in (`q1/`,
// `q2/`...). It is the settings folder's `data/` (take_in.hpp) until the player names another. A
// game may have a folder of its own instead (`fs_data_game`, for the game loaded): that folder IS
// the game's install (it holds `id1/`), so an install the player already has can be named and is
// played where it is. A game's own folder goes before `fs_data`'s, and is that game's alone.
//
// WHERE THE CHOICE IS REMEMBERED: `folders.cfg` in the player's settings folder, never inside a
// data folder (which could not say where it is itself). The window, `secli`, `sesv` and the hub
// read the same file:
//
//     fs_data "/Volumes/Games/shooters_edge"
//     fs_data_q1 "/Users/ann/Games/Quake"
//
// THE COMMAND LINE: `+set fs_data <folder>` (`fs_homedir` and Quake II's `homedir` are other names
// for it), `+set fs_data_<id> <folder>`, or `+set fs_data_game <folder>` for the game started, hold
// for that run alone and ask nothing; with `fs_data` given, the folders remembered are all left
// out, so everything a run writes is under the folder it named.
//
// A FOLDER THAT IS NOT THERE (its drive is out) is never made and never quietly replaced: the
// choice stays, the player is told (`folders_note`), and nothing is taken in for the games it
// holds until it is back.
//
// WHAT IS WRITTEN FOR A GAME in a folder of its own outside the data folder goes in `se/` inside
// that folder (classic/content/game_homes.hpp; client/content/game_home_setup.hpp makes it), so the
// player's own files there are only read.
//
// STARTED IN SUCH A FOLDER (the folder it is run from, or the one it is placed in, is a game's
// install and has an `se/`), a program plays that game alone and keeps everything there: that `se/`
// is the data folder (`only` names the game), `folders.cfg` is not read, and the usual data folder
// is not looked for. A command line that names a data folder, an install or another game is
// followed instead.
//
// IN THE CONSOLE (`add_data_settings`) the settings hold the folders in use. Setting one changes
// nothing until `cfg_save` (`watch_saves`): then the window asks whether to move what is there
// (client/content/data_switch.hpp).
//
// ge:summary The data folder and each game's own, chosen by fs_data and fs_data_game, remembered
// ge:keywords data-folder fs_data fs_data_game fs_homedir homedir folders-cfg own-folder library
// ge:keywords open_folders take_folder_words settle_installs drive-missing add_data_settings
// ge:skill shooter
// ge:test tests/shooters_edge_data_folders_test.cpp
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/installs.hpp"

namespace shooters_edge::client {

inline constexpr std::string_view kDataSetting = "fs_data";
inline constexpr std::string_view kGameDataSetting = "fs_data_game";

// The folders as chosen: `folders.cfg`'s lines, or a command line's.
struct FolderWords {
  std::string data;                                       // `fs_data`, "" the library's
  std::map<std::string, std::string, std::less<>> games;  // `fs_data_<id>` by profile id
  std::string game;                                       // the command line's `fs_data_game`
  std::string plays;                                      // the command line's `fs_basegame`
  bool install = false;  // it names an install itself (`fs_basedir_<id>`, `--root`)
};

// The file the choice is remembered in: `<prefs>/folders.cfg`, "" with no settings folder.
std::string folders_file(const std::string& prefs);
FolderWords read_folders(const std::string& file);
// Written whole or not at all; the file goes when nothing is chosen. False when it cannot be.
bool write_folders(const std::string& file, const FolderWords& words);
// The command line's, taken out of `*plus` (the settings show them once the game runs); the game
// and the install it names are noted and left there.
FolderWords take_folder_words(std::vector<std::string>* plus);

// The folders this run uses.
struct DataFolders {
  std::string root;     // Shooter's Edge's data folder; "" when none can be written
  std::string library;  // the one used when the player names none
  // Each game's own folder, by profile id: absolute, whether it is there or not.
  std::map<std::string, std::string, std::less<>> games;
  std::string missing;  // `fs_data`'s folder when it is not there: `root` is the library's
  std::string file;     // `folders_file`
  // The one game played, in a program started in its folder (§ Started in such a folder); "" every.
  std::string only;

  DataFolders() = default;
  // One data folder and no game apart (a test's, a tool's).
  DataFolders(std::string data) : root(std::move(data)), library(root) {}  // NOLINT
  DataFolders(const char* data) : DataFolders(std::string(data)) {}        // NOLINT

  // The folder game `id` is kept in: its own, else `<root>/<id>`.
  std::string of(std::string_view id) const;
  // Whether `path` lies in the data folder or in a game's own.
  bool holds(const std::string& path) const;
  // Why game `id` cannot be taken in or opened now, in the player's words: the folder it is kept
  // in is not there. "" when it is.
  std::string out_of_reach(std::string_view id) const;
};

// The folders for this run: `said` (the command line's) over `<prefs>/folders.cfg`. `placed` is the
// folder the program is in (a relative folder starts there, and `<placed>/data` is the library's
// when the settings folder cannot be written). `said.game` is not placed yet: `place_game`.
DataFolders open_folders(const std::string& placed, const std::string& prefs,
                         const FolderWords& said = {});
// The folder the program keeps what is its own in (the account signed in, the recordings' index):
// the `se/` it was started beside (§ Started in such a folder), "" when it was started elsewhere,
// and then the player's settings folder is the one.
std::string carried_home(const std::string& placed, const std::string& prefs,
                         const FolderWords& said);
// Whether files can be made in `dir`, or in the nearest folder above it that is there. Makes none.
bool can_write(const std::string& dir);
// The command line's `fs_data_game` given to the game this run starts.
void place_game(DataFolders& folders, const FolderWords& said, const std::string& game,
                const std::string& placed);

// Each game's install in `base` as the folders have it: a game with a folder of its own opens from
// there, or has no install while that folder lacks it (the copy in the shared folder is not used,
// and is never copied over without being asked for). An install outside the data folder that the
// command line names (`plus`) is left.
void settle_installs(BaseGame& base, const DataFolders& folders,
                     const std::vector<std::string>& plus);

// The install of `game` in a folder the player CHOSE for it (its own, or `game` in an `fs_data`
// that is not the usual one), for a program that is told no install: the dedicated server. "" when
// none was chosen, or with `*why` when it is not there or holds no such game.
std::string chosen_install(const DataFolders& folders, std::string_view game, std::string* why);

// The installs' settings as `settled` has them for the games `settle_installs` decided, once the
// configs have run: a config still naming a copy no longer used would open it.
void settle_settings(ge::console::Cvars& cvars, const BaseGame& settled,
                     const DataFolders& folders);

// What to tell the player at the start about folders that are not there: the data folder, then the
// game `playing`'s own, then the others'. "" when all are.
std::string folders_note(const DataFolders& folders, std::string_view playing);

// `fs_data`, `fs_data_game` and the other names of the first, showing what `folders` uses for game
// `playing` ("" none).
void add_data_settings(ge::console::Console& con, const DataFolders& folders,
                       std::string_view playing);
// The settings put to what `folders` uses now: after a change, or another game loaded.
void show_folders(ge::console::Console& con, const DataFolders& folders, std::string_view playing);
// The same for `fs_data_game` alone: another game is played now, and a data folder set but not yet
// saved waits for its `cfg_save`.
void show_game_folder(ge::console::Console& con, const DataFolders& folders,
                      std::string_view playing);
// `cfg_save` and `cfg_save_global` typed set `*saved` once they have saved; add after them.
void watch_saves(ge::console::Console& con, bool* saved);

// A change of folder asked for by the settings.
struct FolderChange {
  bool asked = false;
  std::string game = {};  // the profile whose own folder it is; "" Shooter's Edge's data folder
  std::string from = {}, to = {};
  bool own = false;        // `to` is remembered (false: back to the folder used when none is named)
  std::string error = {};  // why it cannot be, in the player's words; nothing else is set
};
// What the settings ask to change now, one at a time (the data folder first). `placed` as above.
FolderChange folder_change(const ge::console::Console& con, const DataFolders& folders,
                           std::string_view playing, const std::string& placed);
// `folders` after `change`: with `moved`, a game's own folder that lay inside the old data folder
// is where it went. That choice alone is written to the file, first (false, nothing changed, when
// it cannot be): what else the command line named stays this run's.
bool take_change(DataFolders& folders, const FolderChange& change, bool moved);

// `path` for a line of `most` letters: the home folder as `~`, its middle left out when long.
std::string short_path(const std::string& path, size_t most = 200);

}  // namespace shooters_edge::client
