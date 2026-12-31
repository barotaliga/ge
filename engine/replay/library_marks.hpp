// WHAT A PLAYER KEEPS ABOUT A RECORDING: a favourite, tags, a note, how far it was watched and
// when. One file for all games, beside the recordings and never in them.
//
//   RecordingMarks marks;
//   marks.set_file(prefs / "recordings.marks");
//   marks.change(facts, [](RecordingMark& m) { m.favourite = true; });   // written at once
//   if (const RecordingMark* m = marks.find(facts)) ...
//   search_recordings(rows, words, order, today, &marks);                // library_search.hpp
//
// WHICH RECORDING: by its file's name without folder and packing, so a mark stays when the file is
// moved or packed again. Two of one name are told apart by their map and, where the recording says
// it, when it was played; what one of them does not say (a file not read yet) parts nothing.
//
// THE FILE is one JSON object a line, meant to be read and mended by hand:
//   {"file":"final.rec","map":"keep","start":1079640000,"favourite":true,"tags":["final"]}
// It is written whole and swapped in. A damaged line is left out and said in `trouble()`, and stays
// in the file; members this version does not know stay with their mark. Two games open at once
// share it: a change first reads what the other wrote.
//
// All from one thread, the game's.
//
// ge:summary A player's marks on recordings: favourite, tags, note, how far watched, in one file
// ge:keywords recordings demo marks favourite tags note watched resume seen finished library_marks
// ge:keywords recording-mark json-lines
// ge:skill replay
// ge:test tests/replay_library_marks_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/library_rows.hpp"

namespace ge::replay {

struct RecordingMark {
  bool favourite = false;
  std::vector<std::string> tags;
  std::string note;
  int64_t watched_ms = 0;  // how far, from its start
  int64_t seen_s = 0;      // when last, unix seconds; 0 never
  bool finished = false;

  // For the search, made by `change`: plain letters, a line a tag.
  std::string plain_tags, plain_note;
};

class RecordingMarks {
 public:
  RecordingMarks();
  ~RecordingMarks();
  RecordingMarks(const RecordingMarks&) = delete;
  RecordingMarks& operator=(const RecordingMarks&) = delete;

  // Read now; its folder is made at the first write. "": kept in memory alone.
  void set_file(const std::filesystem::path& file);

  // Null: nothing is kept of it. Good until the next change.
  const RecordingMark* find(const RecordingFacts& facts) const;
  // A mark left empty is dropped. False: it could not be written, and `trouble()` says why; the
  // change stands in memory.
  bool change(const RecordingFacts& facts, const std::function<void(RecordingMark&)>& how);
  // A row's, where the copies of one match (library_groups.hpp) share what is kept of them: any
  // one's favourite, tags, note and having been seen are the match's. How far is the file's own.
  // Null: nothing is kept.
  std::unique_ptr<RecordingMark> of_row(const RecordingRows& rows, size_t row) const;
  // That of every row, null where none is; empty when there are no marks at all. Worked out
  // once for a list and good until the next change or the next list asked about.
  std::span<const RecordingMark* const> over(const RecordingRows& rows) const;

  uint64_t number() const;             // another after every change
  const std::string& trouble() const;  // of the last read or write, a line for a player; "" none

 private:
  struct State;
  std::unique_ptr<State> st_;
};

// The tags as a player types them, changed as told: `final` adds one, `-final` takes it off
// (capitals do not matter), each once.
void change_tags(std::vector<std::string>& tags, const std::vector<std::string>& words);

}  // namespace ge::replay
