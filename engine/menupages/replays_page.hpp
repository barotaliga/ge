// THE REPLAYS PAGE: the replays a game has kept, a row each, read from the replay index
// (replay/index.hpp: a directory's replay files), for the player to pick one to watch
// (docs/replays.md § The replay file). Any game adds it to its menu, fills it from its replays'
// directory, and plays the one picked.
//
// - A ROW reads what the index knows without playing anything: when it was recorded (or the
//   file's name), the length (m:ss), and the marked moments (`3 marks`); its hint says the game,
//   the seed and the kinds marked. Newest first: the recorded text, then the path, descending.
// - ACCEPT on a row picks it (`picked`: its path), the game plays it.
// - REFRESH (R, F5) asks the directory again; a file that does not read is a dimmed row saying
//   why (a line the focus skips), never a missing row. An empty directory is one line: "No replays
//   yet".
//
// ge:summary The replays page: the replay index's files as rows, newest first; picked to play
// ge:keywords replays-page replay-browser replays index scan_replays pick watch refresh
// ge:keywords menupages replay_row
// ge:skill ui replay
// ge:test tests/menupages_replays_page_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay/index.hpp"
#include "ui/menu.hpp"

namespace ge::menupages {

// A row's words: the recorded text (else the file's name without its folder and extension), the
// length as m:ss, and "N marks" when any.
std::string replay_row(const ge::replay::IndexEntry& e);

class ReplaysPage {
 public:
  // Reads `dir` (replay::scan_replays) and fills the page `id` in `menu` (added the first time).
  void fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
            const std::string& dir);
  // The same from rows already read (a test, or a game that scans on a thread).
  void fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
            std::vector<ge::replay::IndexEntry> entries, const std::vector<std::string>& problems);
  // A frame's menu event: ACCEPT on a row picks it. True when one was its.
  bool event(const ge::ui::MenuEvent& e);
  // The REFRESH press on its page: the directory read again. True when it was up.
  bool refresh(ge::ui::Menu& menu);

  // The replay picked ("" none) and taken (cleared), for the game to play.
  std::string take_picked() { return std::exchange(picked_, {}); }
  const std::vector<ge::replay::IndexEntry>& entries() const { return entries_; }

 private:
  std::string page_, title_, dir_;
  std::vector<ge::replay::IndexEntry> entries_;
  std::string picked_;
};

}  // namespace ge::menupages
