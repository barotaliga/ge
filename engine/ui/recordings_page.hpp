// DEMOS: pick a recorded game off the disk and watch it. Places to start from (PACKS for the
// ones a game ships in its paks), a check the game runs before playing, a remembered folder and
// sort order, and the modern menu look; a game with its own look borrows the rows instead.
// docs/console.md § The recordings page.
//
// ge:summary A recordings page: places, packed recordings, a check, settings, the modern look
// ge:keywords menu_demo_sort menu_demo_dir watch-a-demo packs-place demos-page recordings-page
// ge:keywords folder-browser play-a-recording recordings_page row-scroll place-chips
// ge:skill ui vfs
// ge:test tests/ui_recordings_page_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "ui/draw.hpp"
#include "ui/menu_view.hpp"
#include "vfs/browse.hpp"

namespace ge::ui {

// Handed over before the page opens. `check` runs on ENTER over a file: true plays it and puts a
// one-line facts text in `words`; false keeps the page up with the reason in `words`; unset plays
// every file. Player places left empty mean the usual ones (vfs::user_places).
struct RecordingsSetup {
  std::vector<vfs::FolderEntry> packed;
  std::vector<vfs::Place> game_places, player_places;
  std::vector<std::string> extensions;
  std::function<bool(const std::string& path, std::string& words)> check;
};

// A frame's keys use the browser's own presses (vfs::BrowseInput: its `pointed` and `click` are
// worked out here from `pointer`); R or F5 is `relist`.
struct RecordingsInput {
  vfs::BrowseInput keys;
  bool relist = false;
  Vec2 pointer;
  bool pointer_moved = false, click = false;
};

enum class RecordingsResult : uint8_t { none, play, leave };

// Boxes a game's own look draws (`take_layout`): a click on one is that key.
enum class LookPress : uint8_t { open, next_place, previous_place, leave };
struct LookButton {
  LookPress press = LookPress::open;
  Rect box;
};

class RecordingsPage {
 public:
  RecordingsPage();
  ~RecordingsPage();
  RecordingsPage(const RecordingsPage&) = delete;
  RecordingsPage& operator=(const RecordingsPage&) = delete;

  // `open` starts fresh each time; `input` once a frame.
  void open(RecordingsSetup setup);
  RecordingsResult input(const RecordingsInput& in);

  // Drawn by the engine over the whole frame; faults it met.
  void draw(DrawList& out, const MenuStyle& style);
  const std::vector<std::string>& problems() const;
  // Or a game's own: the first row to draw when `fits` rows fit, then what it drew.
  int first_row(int fits);
  void take_layout(std::vector<Rect> row_boxes, std::vector<LookButton> buttons,
                   std::vector<std::string> problems);

  // Read by either look.
  std::vector<std::string> place_labels() const;
  int lit_place() const;
  bool in_packs() const;
  const std::vector<vfs::FolderEntry>& rows() const;
  int selected() const;
  const vfs::FolderEntry* selection() const;
  std::string where() const;
  std::string note() const;

  // Once `input` said play.
  const std::string& chosen() const;
  const std::string& facts() const;

  // The two saved settings (the folder to come back to, the sort).
  void add_settings(console::Cvars& cvars);
  const std::string& folder_setting() const;
  int order_setting() const;

  struct State;

 private:
  RecordingsResult press_packs(const RecordingsInput& in, int under);
  RecordingsResult press_folder(const RecordingsInput& in, int under);
  std::unique_ptr<State> st_;
};

}  // namespace ge::ui
