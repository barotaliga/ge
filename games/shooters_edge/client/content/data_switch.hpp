// THE DATA FOLDER CHANGED WHILE THE GAME RUNS (`fs_data`, `fs_data_game`, then `cfg_save`):
//
// - The settings saved (data_folders.hpp's `watch_saves`), the window asks on a page of its own
//   (menu/question_page.hpp) whether to move what the folder in use holds. YES moves it
//   (data_move.hpp, the share on the console's foot) and goes on from the new folder. NO goes on
//   from the new folder and leaves the old one as it is, unused. CANCEL, or leaving the page, keeps
//   the folder in use. With nothing to move, nothing is asked.
// - The choice is remembered (`folders.cfg`) only once the new folder holds everything, and the old
//   files go only once the game plays from the new one.
// - A new data folder with settings of its own (one used before, another machine's drive) gives
//   its settings; they are never written over by this one's.
// - A game's new folder that lacks the game: the player is told to add it, and plays on from the
//   old files until the game is loaded again.
//
// ge:summary fs_data and fs_data_game taking hold in the window: the question, the move, the switch
// ge:keywords data-switch data_frame fs_data fs_data_game move-question cfg_save main-stages
// ge:skill shooter
// ge:test tests/shooters_edge_data_folders_test.cpp
#pragma once

#include <string>

#include "shooters_edge/client/content/data_folders.hpp"
#include "shooters_edge/client/content/data_move.hpp"
#include "shooters_edge/menu/question_page.hpp"

namespace shooters_edge::client {

// The window's folders and a change of them under way.
struct DataSwitch {
  DataFolders folders;
  std::string placed;  // the folder the program is in
  std::string note;    // the games whose folder cannot be written (game_home_setup.hpp)
  bool saved = false;  // the settings were saved: is another folder asked for?
  FolderChange change;
  DataMove move;
  // The new folder is in use and the old files wait for the game to open from `opening` ("" when
  // it need not).
  bool removing = false;
  std::string opening;
};

// The question for `change`: the folders and what the old one holds (`size`), each line at most
// `most` letters.
menu::Question move_question(const FolderChange& change, const FolderSize& size, size_t most = 26);

}  // namespace shooters_edge::client
