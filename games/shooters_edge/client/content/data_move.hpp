// A DATA FOLDER MOVED TO ANOTHER PLACE, so that a stop at any moment loses nothing: every file is
// in the new folder and checked before one is taken from the old.
//
// 1. `move_copy`: each file of the old folder is put in the new one: linked where both are on the
//    same disk (at once, no space used), else copied to a temporary file, read back and compared,
//    then named. A file already there with the same bytes is used as it is (a folder that holds the
//    game's packs gets no second copy: names are matched in any case, `ID1/PAK0.PAK` is
//    `id1/pak0.pak`). A file there that DIFFERS is left as it is, and so is the old one: `left`
//    names it. Nothing in the new folder is ever written over.
// 2. `move_again`: files written in the old folder since (the settings saved, a recording) are
//    brought over too, once the caller has stopped writing there.
// 3. The caller remembers the new folder and opens the game from it.
// 4. `move_remove`: each old file whose copy is there is removed, then the folders left empty.
//
// Stopped before 3 the old folder is whole and still the one used; asked again, what was copied is
// found there and not copied twice.
//
// `DataMove` runs step 1 on a thread of its own, the share done on the console's foot, as a game
// taken in shows it (take_in.hpp's TakeIn). The window closing stops it after the file it is at.
//
// ge:summary A data folder moved: linked or copied, compared, then the old files removed
// ge:keywords data-move move_copy move_again move_remove hard-link copy verify never-overwrite
// ge:keywords fs_data fs_data_game progress left-behind
// ge:skill shooter
// ge:test tests/shooters_edge_data_folders_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "console/view.hpp"

namespace shooters_edge::client {

struct MovedFile {
  std::string rel;           // in the old folder, '/' between its parts
  std::filesystem::path to;  // in the new one
  uint64_t size = 0;         // as copied, with `time`: a file changed since is not removed
  std::filesystem::file_time_type time = {};
  bool ours = false;  // made by this move (false: it was there already, the same)
};

struct MoveState {
  std::string from, to;
  // A file's place in the new folder by its place in the old (game_home_setup.hpp's `moved_place`);
  // none: the same.
  std::function<std::filesystem::path(const std::filesystem::path&)> place = {};
  std::vector<MovedFile> files;   // in the new folder and checked
  std::vector<std::string> left;  // those that stay in the old one: another of the name is there
  uint64_t bytes = 0;             // of `files`
  size_t removed = 0;
};

// What a folder holds: files and bytes. Links are not followed.
struct FolderSize {
  size_t files = 0;
  uint64_t bytes = 0;
};
FolderSize folder_size(const std::string& dir);
// "312 files, 1.4 GB".
std::string size_words(const FolderSize& size);

// Step 1. `share` is told how much is done, 0 to 1; `stop` ends it early (false, `*error` empty).
// False with the player's words in `*error` when a file cannot be read or written, or the disk is
// too full.
bool move_copy(MoveState& m, std::string* error, const std::function<void(double)>& share = {},
               const std::atomic<bool>* stop = nullptr);
// Step 2.
bool move_again(MoveState& m, std::string* error);
// Step 4; what could not be removed, or changed since, joins `left`.
void move_remove(MoveState& m);
// What was moved and what was left, for the console, a line each.
std::vector<std::string> move_words(const MoveState& m);

class DataMove {
 public:
  DataMove() = default;
  DataMove(const DataMove&) = delete;
  DataMove& operator=(const DataMove&) = delete;
  ~DataMove();
  void start(const std::string& from, const std::string& to,
             std::function<std::filesystem::path(const std::filesystem::path&)> place = {});
  bool running() const { return thread_.joinable(); }
  // True once, when the copying has ended: `state()` with `*error` empty, or why it stopped.
  bool finished(std::string* error);
  void show(ge::console::ConsoleView& view);
  MoveState& state() { return state_; }

 private:
  std::thread thread_;
  std::mutex mu_;
  std::atomic<bool> stop_{false};
  MoveState state_;  // the thread's while it runs
  std::string error_;
  double share_ = 0;
  bool done_ = false, held_ = false;
};

}  // namespace shooters_edge::client
