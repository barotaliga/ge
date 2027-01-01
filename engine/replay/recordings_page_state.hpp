// What a RecordingsPage holds, for its own files alone: recordings_page.cpp (the list and the
// presses), recordings_page_rows.cpp (what a row says),
// recordings_page_eyes.cpp (one match's copies and whose eyes there are), recordings_page_side.cpp
// (the panel's lists), recordings_page_net.cpp (the sites on the net), recordings_page_share.cpp (a
// copy or a clip to hand on), recordings_page_words.cpp (the foot and the keys),
// recordings_page_look.cpp and recordings_page_panel.cpp (the drawing).
//
// ge:summary The recordings page's state, shared by its presses, its lists and its look
// ge:keywords recordings-page demos-page page-state
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#pragma once

#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "replay/picture_shelf.hpp"
#include "replay/recordings_page.hpp"

namespace ge::replay {

struct RecordingsPage::State {
  struct Found {
    uint32_t row = 0;
    enum class In : uint8_t { read, packed, net } in = In::read;
    uint32_t by = 0;  // the one of its copies the order placed it by
    uint8_t how = 0;  // `RecordingHit::how`
  };
  enum class Focus : uint8_t { rows, folders, search, tags, address };
  struct Place {
    std::string name, folder;  // no folder: every one
    bool packed = false;
    std::string site{};  // its address; its recordings alone
  };
  // A panel row's meaning: what ENTER does with it.
  struct Act {
    enum class Kind : uint8_t { from, eyes, ask, play, copy, clip } kind = Kind::from;
    int64_t from_ms = 0, to_ms = -1;
    int eyes = -1;
    std::string who = {};
    int64_t moment_ms = -1;  // of a moment's own row
    std::string words = {};  // the search asked, or the file's name
    Found found = {};
  };

  RecordingsSetup setup;
  PlainName plain;
  std::shared_ptr<const RecordingRows> shipped = std::make_shared<RecordingRows>(), read = shipped,
                                       net = shipped;
  std::vector<Found> found;
  std::string words, found_words, tag_words, address;
  // What was asked of a recording that is still on the net: done once it is here, if it is still
  // the one picked. No path: nothing.
  struct Wish {
    std::string path;
    char letter = 0;  // 0: played, from `start`
    RecordingStart start;
  } wish;
  int32_t order = -kByDate, found_order = -kByDate;
  uint64_t found_marks = 0;
  size_t at = 0, top = 0, fits = 10;
  size_t known_at = 0;  // while an address is typed: which known one it shows, past the last none
  std::string still_words;  // the search as it stood, and since when
  double still_s = 0;
  bool held = false;  // the player picked this row: it stays picked wherever more rows move it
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
  bool scrolls = false;  // the scores over the whole window have more lines than fit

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

  mutable PictureShelf shelf;  // `pictures()` reads on as it is asked

  ui::Vec2 pointer;
  bool been_over = false;  // it has been over the page
  std::string names_of;    // the recording whose names `boxes` has

  RecordingFacts chosen;
  std::vector<RecordingFacts> chosen_copies;
  RecordingStart start;
  std::string pick_from, note;
  Boxes boxes;
  std::vector<std::string> faults;

  const RecordingRows& rows_of(const Found& f) const {
    return f.in == Found::In::packed ? *shipped : f.in == Found::In::net ? *net : *read;
  }
  const RecordingFacts& facts(const Found& f) const { return rows_of(f)[f.row]; }
  const RecordingFacts* picked() const { return at < found.size() ? &facts(found[at]) : nullptr; }
  RecordingMarks* marks() const { return setup.settings ? setup.settings->marks : nullptr; }
  const MyMatches* mine() const { return setup.settings ? setup.settings->mine : nullptr; }
  std::unique_ptr<RecordingMark> mark(const Found& f) const;  // null: nothing is kept
  bool change_mark(const Found& f, const std::function<void(RecordingMark&)>& how);
  // The place its watching goes on from, 0 when from the start.
  int64_t goes_on_at(const RecordingFacts& f) const;

  void find();
  void take_rows(std::shared_ptr<const RecordingRows>& list,
                 std::shared_ptr<const RecordingRows> now);
  std::vector<Found> find_in(Found::In in) const;
  void find_again();  // another question: its first answer is picked
  void list_places();
  void list_folders();
  void list_columns();
  void keep_columns();
  size_t own_folders() const;
  void show(RecordingsView v);

  // One match recorded more than once (recordings_page_eyes.cpp).
  std::vector<uint32_t> copies(const Found& f) const;  // itself among them; the best first
  size_t views(const Found& f) const;
  size_t place_of(const std::string& path) const;  // in `found`, by itself or a copy; past it: none
  struct Watched {
    Found in;
    std::string name;  // as it writes him
  };
  // Where the picked match can be watched through this player of its facts.
  std::optional<Watched> watched(size_t player) const;
  int lit() const;
  const RecordingName* name_under(ui::Vec2 at) const;
  RecordingsResult play_name(const RecordingName& name);
  int moment_under(ui::Vec2 at) const;
  RecordingsResult play_moment(int moment);
  bool tell_recorders();
  Act own_view(const std::string& name, Act otherwise) const;

  RecordingsResult play(const Found& f, RecordingStart from);
  RecordingsResult play_picked(bool from_start);
  RecordingsResult press_list(const RecordingsInput& in);
  RecordingsResult press_line(const RecordingsInput& in);
  RecordingsResult press_letter(char letter);
  RecordingsResult press_board(const RecordingsInput& in);
  RecordingsResult press_folders(const RecordingsInput& in);
  void press_columns(const RecordingsInput& in);
  RecordingsResult press_address(const RecordingsInput& in);

  // Recordings on the net (recordings_page_net.cpp).
  static std::string says_of(const NetSite& site);
  bool listed(const RecordingFacts& f, const Place& place) const;
  int site_of(const RecordingFacts& f) const;  // -1: it is a file here
  bool on_the_net(const RecordingFacts& f) const { return site_of(f) >= 0; }
  void ask_net();
  void take_net();
  bool wants_file(const RecordingFacts& f, char letter, RecordingStart from = {});
  RecordingsResult grant();
  std::string net_foot(const RecordingFacts* f) const;
  size_t sites() const { return setup.net != nullptr ? setup.net->sites().size() : 0; }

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

  void copy_out(const Found& f, const std::string& name);
  void make_film(const RecordingFacts& f, const Act& a);
  RecordingFilm film_of(const RecordingFacts& f) const;
  void take_copied();
};

// The last letter off a line being typed.
void drop_letter(std::string& s);

// A step through `count` rows by the keys and the wheel.
size_t stepped(size_t at, size_t count, const RecordingsInput& in, size_t page);
bool steps(const RecordingsInput& in);

// The name a copy or a clip of it gets, by the player's own templates; no folder, no ending.
std::string shared_name(const RecordingFacts& facts, const PlainName& plain,
                        const console::Cvars* cvars);
// A file's whole ending, its packing with it: ".rec.gz".
std::string whole_ending(std::string_view file_name);

}  // namespace ge::replay
