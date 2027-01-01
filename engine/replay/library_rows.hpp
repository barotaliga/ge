// THE RECORDINGS A PLAYER HAS, AS ROWS: what each one tells of itself (`RecordingFacts`: the map,
// the players and their scores, when, how long) and an unchanging list of them (`RecordingRows`)
// that a menu draws from and a search walks. A game's reader fills the facts from its own format;
// nothing here reads one.
//
// A LIST NEVER CHANGES once made. The library (library.hpp) makes another when it has read more, so
// whoever holds one reads it with no lock, for as long as it likes. Making one is where the time
// goes, on a thread of the library's: every word a search may meet is written out in plain small
// letters, all rows' in one run of text (`text`), and the rows are put in each order a list may be
// asked in. A search is then one walk through that text (library_search.hpp).
//
// PLAIN LETTERS: case is folded and accents come off (core/search_words.hpp), and a game whose
// names are decorated (coloured, drawn letters of its own font) hands in how one is read as plain
// text.
//
// ge:summary What a recording tells of itself, and an unchanging list of recordings ready to search
// ge:keywords recording recordings demo demos facts players teams scores scoreboard rows snapshot
// ge:keywords recording-facts recording-rows no-figure plain-letters accents case-fold orders
// ge:skill replay
// ge:test tests/replay_library_search_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/search_words.hpp"
#include "replay/library_groups.hpp"

namespace ge::replay {

using core::plain_letters;

// A figure the recording does not say.
inline constexpr int32_t kNoFigure = std::numeric_limits<int32_t>::min();

struct RecordedPlayer {
  std::string name, team;
  int32_t score = kNoFigure, deaths = kNoFigure, ping = kNoFigure, minutes = kNoFigure;
  bool spectator = false;
  uint8_t top = 0, bottom = 0;  // colours, 0 to 15
};

struct RecordedTeam {
  std::string name;
  int32_t score = kNoFigure;
};

// `elsewhere`: another game's file, by its ending one of ours. The library knows it and shows it to
// nobody, so no row has it.
enum class ReadState : uint8_t { waiting, ok, refused, elsewhere };

struct RecordingFacts {
  // The library's own: a reader leaves these, bar `read` for another game's file.
  std::string path, name;  // the whole path, and the file's own name
  uint64_t bytes = 0;
  int64_t written_s = 0;  // the file's time, unix seconds
  // The folders it lies in, `/` between: under the player's folder, or at the site that lists it.
  std::string folder;
  ReadState read = ReadState::waiting;
  std::string why;  // of a refused one: one line for a player
  // The reader's. Empty text: the recording does not say.
  std::string format, game, map, map_title, mode, server, recorder;
  std::string event;         // the cup or league it belongs to, or a match's own tag
  int64_t start_s = 0;       // unix seconds; 0 unknown: the file's time stands for it
  int64_t duration_ms = -1;  // -1 unknown
  bool teamplay = false;
  std::vector<RecordedPlayer> players;
  std::vector<RecordedTeam> teams;

  int64_t when_s() const { return start_s != 0 ? start_s : written_s; }
};

// The places a search looks in, in the order their text is kept.
enum RecordingField : uint8_t {
  kFieldName,
  kFieldMap,    // the map's file name and its title
  kFieldTitle,  // the title alone: `kFieldMap`'s second half
  kFieldPlayers,
  kFieldTeams,
  kFieldServer,
  kFieldMode,
  kFieldEvent,
  kFieldFolder,
  kFieldDate,
  kFieldScores,
  kFieldCount,
  // The player's own marks (library_marks.hpp), beside the text.
  kFieldTags = kFieldCount,
  kFieldNote,
  kFieldMark,
};

// The orders a list may be in; the same number below zero is that order from its other end. The
// last two go by the player's marks (library_marks.hpp), then by date: `-kBySeen` is what was
// watched last first, `-kByFavourite` the favourites first, each part newest first.
enum RecordingOrder : uint8_t {
  kByName = 1,
  kByDate = 2,
  kBySize = 3,
  kByMap = 4,
  kByLength = 5,
  kBySeen = 6,
  kByFavourite = 7
};
inline constexpr int kRowOrders = 5;  // those a list is kept in
inline constexpr int kRecordingOrders = 7;

// A decorated name (a player's, a team's, a server's) as plain text, for comparing alone: the facts
// keep it byte for byte as the recording has it.
using PlainName = std::function<std::string(std::string_view)>;

// One recording and its words as a search reads them. Made once when it is read.
struct Recording {
  RecordingFacts facts;
  std::string text;                             // every field's, each ended by a zero byte
  std::array<uint32_t, kFieldCount> ends{};     // where each field ends in `text`
  int64_t day = 0;                              // the player's own calendar day it was played
  int32_t least = kNoFigure, most = kNoFigure;  // of all its scores
  // The facts' teams, then its players: each one's place among the names of `kFieldTeams`, -1 none.
  std::vector<int16_t> team_of;
  std::string recorder;  // the facts', in plain letters as the players' names are
  MatchKey key;          // which match it is
};
using RecordingRef = std::shared_ptr<const Recording>;

// The names in `kFieldPlayers` (every player's, in the facts' order) or `kFieldTeams` (each once)
// in plain letters; good as long as `r`.
std::vector<std::string_view> plain_names(const Recording& r, RecordingField field);
// Those who played against each other: the teams, two or more, or the two players of a duel. Empty
// when everybody was for himself.
struct MatchSide {
  std::string name, plain;
  int32_t score = kNoFigure;  // a team's own, or else its players' together
  std::vector<int> players;   // places in the facts'
};
std::vector<MatchSide> match_sides(const Recording& r);

// `utc_offset_s`: how far the player's clock is ahead at that moment.
RecordingRef make_recording(RecordingFacts facts, const PlainName& plain, int64_t utc_offset_s);

struct RecordingRows {
  uint64_t number = 0;  // another for every list the library makes
  std::vector<RecordingRef> list;

  std::string text;                   // all rows' texts, one after another
  std::vector<uint32_t> begin;        // each row's start in it, and the end of the last
  std::array<uint32_t, 256> often{};  // how many times each byte is in it
  std::array<std::vector<uint32_t>, kRowOrders> orders;  // the rows in each kept order
  RecordingGroups groups;                                // copies and series (library_groups.hpp)

  size_t size() const { return list.size(); }
  const RecordingFacts& operator[](size_t row) const { return list[row]->facts; }
};

std::shared_ptr<const RecordingRows> make_rows(std::vector<RecordingRef> list, uint64_t number);

}  // namespace ge::replay
