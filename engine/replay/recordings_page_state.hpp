// What a RecordingsPage holds, for its own files alone: recordings_page.cpp (the list and the
// presses), recordings_page_rows.cpp (what a row says), recordings_page_side.cpp (the panel's
// lists), recordings_page_share.cpp (a copy or a clip to hand on), recordings_page_words.cpp (the
// foot and the keys), recordings_page_look.cpp and recordings_page_panel.cpp (the drawing).
//
// ge:summary The recordings page's state, shared by its presses, its lists and its look
// ge:keywords recordings-page demos-page page-state
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#pragma once

#include <future>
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
  enum class Focus : uint8_t { rows, folders, search, tags };
  struct Place {
    std::string name, folder;  // no folder: every one
    bool packed = false;
  };
  // A panel row's meaning: what ENTER does with it.
  struct Act {
    enum class Kind : uint8_t { from, eyes, ask, play, copy, clip } kind = Kind::from;
    int64_t from_ms = 0, to_ms = -1;
    int eyes = -1;
    std::string words = {};  // the search asked, or the file's name
    Found found = {};
  };

  RecordingsSetup setup;
  PlainName plain;
  std::shared_ptr<const RecordingRows> shipped = std::make_shared<RecordingRows>(), read = shipped;
  std::vector<Found> found;
  std::string words, found_words, tag_words;
  int32_t order = -kByDate, found_order = -kByDate;
  uint64_t found_marks = 0;
  size_t at = 0, top = 0, fits = 10;
  Focus focus = Focus::rows;
  RecordingsView view = RecordingsView::list;
  std::vector<Place> places;
  size_t place_at = 0;

  std::string columns_text = "date who score mode map", columns_read;
  std::vector<ColumnRow> column_rows;
  std::vector<RecordingColumn> columns;
  size_t column_at = 0;

  std::vector<Folder> folders;
  size_t folder_at = 0;
  size_t line_top = 0;

  RecordingsSide side = RecordingsSide::scores;
  std::string side_who;         // moments: one player's, "" everyone's
  bool side_opponents = false;  // own matches: by opponent, not by map
  std::vector<SideRow> side_rows;
  std::vector<Act> side_acts;
  std::string side_note, side_title;
  size_t side_at = 0, side_top = 0, side_fits = 10;
  std::string side_of;  // the recording whose list stands, to begin a new one's at its top
  const RecordingStory* told = nullptr;

  struct Copied {
    std::string path, why;
  };
  std::future<Copied> copying;

  RecordingFacts chosen;
  RecordingStart start;
  std::string pick_from, note;
  Boxes boxes;
  std::vector<std::string> faults;

  const RecordingRows& rows_of(const Found& f) const { return f.packed ? *shipped : *read; }
  const RecordingFacts& facts(const Found& f) const { return rows_of(f)[f.row]; }
  const RecordingFacts* picked() const { return at < found.size() ? &facts(found[at]) : nullptr; }
  RecordingMarks* marks() const { return setup.settings ? setup.settings->marks : nullptr; }
  const MyMatches* mine() const { return setup.settings ? setup.settings->mine : nullptr; }
  const RecordingMark* mark(const RecordingFacts& f) const;
  // The place its watching goes on from, 0 when from the start.
  int64_t goes_on_at(const RecordingFacts& f) const;

  void find();
  void find_in(const RecordingRows& rows, bool packed);
  void find_again();  // another question: its first answer is picked
  void list_places();
  void list_folders();
  void list_columns();
  void keep_columns();
  size_t own_folders() const;
  void show(RecordingsView v);

  RecordingsResult play(const Found& f, RecordingStart from);
  RecordingsResult play_picked(bool from_start);
  RecordingsResult press_list(const RecordingsInput& in);
  RecordingsResult press_line(const RecordingsInput& in);
  RecordingsResult press_letter(char letter);
  RecordingsResult press_board(const RecordingsInput& in);
  RecordingsResult press_folders(const RecordingsInput& in);
  void press_columns(const RecordingsInput& in);

  bool has_side(RecordingsSide s) const;
  void open_side(RecordingsSide s);
  void build_side();
  void tell_moments();
  void tell_players();
  void tell_record();
  void tell_together();
  void tell_share();
  void turn_side(int by);
  RecordingsResult press_side(const RecordingsInput& in);
  RecordingsResult act(const Act& a);

  void copy_out(const RecordingFacts& f, const std::string& name);
  void take_copied();
};

// A step through `count` rows by the keys and the wheel.
size_t stepped(size_t at, size_t count, const RecordingsInput& in, size_t page);
bool steps(const RecordingsInput& in);

// The name a copy or a clip of it gets, by the player's own templates; no folder, no ending.
std::string shared_name(const RecordingFacts& facts, const PlainName& plain,
                        const console::Cvars* cvars);
// A file's whole ending, its packing with it: ".rec.gz".
std::string whole_ending(std::string_view file_name);

}  // namespace ge::replay
