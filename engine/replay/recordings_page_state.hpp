// What a RecordingsPage holds, for its two files alone (recordings_page.cpp, the presses;
// recordings_page_look.cpp, the drawing).
//
// ge:summary The recordings page's state, shared by its presses and its look
// ge:keywords recordings-page demos-page page-state
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "replay/recordings_page.hpp"

namespace ge::replay {

struct RecordingsPage::State {
  struct Found {
    uint32_t row = 0;
    bool packed = false;
  };

  RecordingsSetup setup;
  PlainName plain;
  std::shared_ptr<const RecordingRows> shipped = std::make_shared<RecordingRows>(), read = shipped;
  std::vector<Found> found;
  std::string words, found_words;
  int32_t order = -kByDate, found_order = -kByDate;
  size_t at = 0, top = 0, fits = 10;
  bool typing = false;
  RecordingsView view = RecordingsView::list;
  std::vector<Folder> folders;
  size_t folder_at = 0;
  RecordingFacts chosen;
  std::string pick_from, note;
  std::vector<ui::Rect> boxes;
  std::vector<std::string> faults;

  const RecordingFacts& facts(const Found& f) const;
  void find();
  void list_folders();
  size_t own_folders() const;
  void show(RecordingsView v);
  RecordingsResult play();
  RecordingsResult press_list(const RecordingsInput& in, size_t pointed);
  RecordingsResult press_board(const RecordingsInput& in);
  RecordingsResult press_folders(const RecordingsInput& in, size_t pointed);
};

}  // namespace ge::replay
