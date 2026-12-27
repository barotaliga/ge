// DEMOS: the recordings a player has, as a menu page any game opens (docs/console.md § The
// recordings page). It lists a RecordingLibrary, finds as the player types, shows the match and the
// scores of the row picked, and keeps the player's folders.
//
//   page.open({.library = &lib, .settings = &lib_settings, .cvars = &con.cvars(), .packed =
//   shipped}); switch (page.input(presses)) {
//     case RecordingsResult::play: play(page.chosen()); break;
//     case RecordingsResult::pick_folder: platform::pick_folder(window, "Demos"); break;
//     ...
//   }
//   page.draw(list, style);                      // or a look of the game's own over what it reads
//
// THREE VIEWS. `list`: the search line and what it finds. `board`: one recording's scores over the
// whole screen. `folders`: the game's own and the player's.
//
// SPACE is a letter while the player types and opens the scores otherwise: letters and BACKSPACE
// start the typing, a step to another row ends it (`typing()`).
//
// THE LIST KEEPS THE ROW while the library reads on: more recordings come in above and below, and
// the one picked stays picked, by its path.
//
// ge:summary The recordings page any game opens: search as you type, scores, folders, play
// ge:keywords demos-page recordings-page watch-a-demo demo-browser search scoreboard folders
// ge:keywords menu_demo_sort add-folder change-folder space-opens-scores recordings_page
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "replay/library_search.hpp"
#include "replay/library_settings.hpp"
#include "ui/draw.hpp"
#include "ui/menu_view.hpp"

namespace ge::replay {

// Handed over as the page opens; what it points to outlives the page's use.
struct RecordingsSetup {
  RecordingLibrary* library = nullptr;
  const LibrarySettings* settings = nullptr;  // its `own` folders are shown first
  console::Cvars* cvars = nullptr;            // holds `demo_folders`
  std::vector<RecordingFacts> packed;         // shipped inside the game's files; listed first
  // Run on a recording before it plays: false keeps the page up with `why`, a line for a player.
  std::function<bool(const RecordingFacts& facts, std::string& why)> check;
};

enum class RecordingsView : uint8_t { list, board, folders };

struct RecordingsInput {
  bool up = false, down = false, page_up = false, page_down = false, home = false, end = false;
  bool accept = false, back = false;
  bool erase = false;    // BACKSPACE
  bool remove = false;   // DELETE: a folder leaves the list, or the search is emptied
  bool folders = false;  // TAB
  bool relist = false;   // F5
  std::string typed;     // text typed this frame, a space with it
  int wheel = 0;         // rows down
  ui::Vec2 pointer;
  bool pointer_moved = false, click = false;
};

enum class RecordingsResult : uint8_t {
  none,
  play,         // `chosen()`
  leave,        //
  pick_folder,  // open the system's folder chooser at `pick_from()`; answer with `folder_picked`
};

class RecordingsPage {
 public:
  RecordingsPage();
  ~RecordingsPage();
  RecordingsPage(const RecordingsPage&) = delete;
  RecordingsPage& operator=(const RecordingsPage&) = delete;

  void add_settings(console::Cvars& cvars);  // `menu_demo_sort`

  void open(RecordingsSetup setup);
  RecordingsResult input(const RecordingsInput& in);
  void folder_picked(const std::string& path);  // "": the player closed the chooser
  // The recording to play, once `input` said so.
  const RecordingFacts& chosen() const;
  const std::string& pick_from() const;

  // The engine's look, over the whole frame. `problems`: what did not fit.
  void draw(ui::DrawList& out, const ui::MenuStyle& style);
  const std::vector<std::string>& problems() const;

  // What either look reads. `refresh` first, once a frame: the library may have read more.
  void refresh();
  RecordingsView view() const;
  size_t count() const;  // recordings found
  size_t selected() const;
  const RecordingFacts& row(size_t i) const;
  const RecordingFacts* selection() const;  // null: nothing found
  const std::string& words() const;
  bool typing() const;
  const std::string& note() const;
  LibraryState library_state() const;
  std::string plain(std::string_view name) const;  // a decorated name as plain letters
  struct Folder {
    std::string path;
    bool own = false;  // the game's: it stays
  };
  const std::vector<Folder>& folders() const;  // the row after the last adds one
  size_t folder_selected() const;
  // The first row to draw when `fits` rows fit, of the view shown.
  size_t first_row(size_t fits);
  // The boxes a look drew its rows in, from `first_row` on, for the pointer.
  void take_rows(std::vector<ui::Rect> boxes);

  struct State;

 private:
  std::unique_ptr<State> st_;
};

// A match's players as a board lists them: the best team first when they played in teams, the
// highest score first within it, spectators last. Positions in `facts.players`.
std::vector<size_t> board_order(const RecordingFacts& facts);

// The lines a row and the panel show: "2004-03-19 21:40", "12:30", and the sides with their scores
// ("red 30  blue 12", or the two or more best players).
std::string when_text(const RecordingFacts& facts);
std::string length_text(const RecordingFacts& facts);
std::string sides_text(const RecordingFacts& facts, const PlainName& plain, size_t most);

}  // namespace ge::replay
