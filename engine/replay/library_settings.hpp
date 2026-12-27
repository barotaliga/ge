// THE RECORDINGS LIBRARY'S SETTING AND COMMANDS, the same in every game with a library: which
// folders are searched, and the list from the console.
//
//   demo_folders            the player's folders, words apart; one with a space in single quotes
//   demo_folder_add PATH    one more
//   demo_folder_remove X    by its path, or its number in the list `demo_folder_remove` prints
//   demo_find WORDS         library_search.hpp's words; prints what it finds, newest first
//   demo_favourite DEMO     a favourite, or no longer one      (library_marks.hpp keeps these
//   three) demo_tag DEMO TAGS      tags put on; -TAG takes one off; none: lists them demo_note DEMO
//   TEXT     a note; "" takes it off; none: prints it demo_index [again]      how far the reading
//   is; `again` reads everything again
//
// DEMO is a file's name, with its extension or not, its path, or words that find one demo alone.
//
// The game's own folders (`own`) are always searched, first, and are never written in the setting.
// A menu's FOLDERS page calls the functions here, so it and the console cannot differ. Quotes are
// single because a config's line is in double ones.
//
// ge:summary The demo_folders setting and the console's commands of the recordings library
// ge:keywords demo_folders demo_folder_add demo_folder_remove demo_find demo_index folders setting
// ge:keywords demo_favourite demo_tag demo_note
// ge:keywords recordings library console add-folder change-folder remove-folder
// ge:skill replay console
// ge:test tests/replay_library_settings_test.cpp
#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "replay/library.hpp"
#include "replay/library_marks.hpp"
#include "replay/library_record.hpp"

namespace ge::replay {

// Lives as long as the console it is added to.
struct LibrarySettings {
  RecordingLibrary* library = nullptr;
  std::vector<std::string> own;     // the game's folders; `apply_folders` after another game's
  std::string folders;              // `demo_folders`
  RecordingMarks* marks = nullptr;  // null: none are kept
  const MyMatches* mine = nullptr;  // the player's names, for `demo_find is:won`; null: not known
};

void add_library_settings(console::Console& con, LibrarySettings& settings);
// The library told of the game's folders and the player's.
void apply_folders(LibrarySettings& settings);

std::vector<std::string> folder_words(std::string_view setting);
std::string folder_setting(std::span<const std::string> folders);

// The player's folders changed, as if typed. False: it is there already, or there is none such.
bool add_recording_folder(console::Cvars& cvars, const std::string& path);
bool change_recording_folder(console::Cvars& cvars, size_t index, const std::string& path);
bool remove_recording_folder(console::Cvars& cvars, size_t index);

// One recording in a line of the console: date, map, who played and the score, the file.
// `plain`: how the game reads a decorated name as text (none: as the recording has it).
std::string recording_line(const RecordingFacts& facts, const PlainName& plain = {});

}  // namespace ge::replay
