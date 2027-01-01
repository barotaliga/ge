// A SEARCH THROUGH RECORDINGS, as a player types it: every word must be found, a part of a word is
// enough, and capitals and accents do not matter.
//
//   dm3 quad            the words anywhere: name, map, map's title, players, teams, server, mode,
//                       date
//   "red alert"         one text
//   9 vs dr  "red alert" v blue
//                       the two stood against each other (library_versus.hpp); best first
//   -bots               leaves out what has it
//   map:dm3             in that one place; also name: title: player: team: server: mode:
//                       event: folder:
//   30-12  30:12        the result, either way round, of two teams or of a duel's two players (or
//                       that text anywhere)
//   score:100           someone or some team had it; score:>100, score:<0, score:30-12
//   2004  2004-03  3/2004  19.3.2004  19 march 2004  19 mar  today  2004..2006
//                       played then, or that text anywhere (library_dates.hpp has every form)
//   date:2004-03        played then and nothing else; date:2004-03-19.., date:..yesterday
//   tag:final  note:rocket            the player's own marks (library_marks.hpp); plain words find
//                                     them too
//   is:favourite  is:new  is:started  is:watched
//
// A word half typed (`map:`, a lone `-`) asks for nothing yet, and a place nobody knows (`foo:x`)
// is plain text. A word costs about a millisecond among ten thousand recordings (`labs
// recordings`).
//
// ge:summary A player's search words matched against a list of recordings, in the order asked for
// ge:keywords demo search find filter recordings words quotes exclude date-range today yesterday
// ge:keywords tag note favourite new started watched marks
// ge:keywords score result map player team server mode search_recordings
// ge:skill replay
// ge:test tests/replay_library_search_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "replay/library_marks.hpp"
#include "replay/library_record.hpp"
#include "replay/library_rows.hpp"

namespace ge::replay {

struct RecordingHit {
  uint32_t row = 0;
  uint16_t fields = 0;  // where the words were found: a bit per RecordingField
  // With an `A vs B` among the words, how well it says so, and the list is by it first:
  // 1 whole names on two sides, 2 the file's name says it, 3 that with more letters grown on to it,
  // 4 only a folder says it, 5 parts of the names on two sides. 0: no such words.
  uint8_t how = 0;
  bool in(RecordingField f) const { return (fields >> f & 1) != 0; }
};

// `order`: a RecordingOrder, or the same below zero from its other end (-2: newest first).
// `today`: the player's own day as days since 1970; `player_today()` for now.
// `marks`: the player's; null: none. `mine`: his names, for `is:mine`, `is:won`, `is:lost` and
// `is:drawn`; null or with no name in it, those find nothing.
std::vector<RecordingHit> search_recordings(const RecordingRows& rows, std::string_view words,
                                            int order, int64_t today,
                                            const RecordingMarks* marks = nullptr,
                                            const MyMatches* mine = nullptr);
// Whether `a` stands before `b` in that order: lists searched apart are laid together by it.
// `of_a`, `of_b`: their marks as `RecordingMarks::over` has them, null none.
bool stands_before(const Recording& a, const Recording& b, int order,
                   const RecordingMark* of_a = nullptr, const RecordingMark* of_b = nullptr);
int64_t player_today();

}  // namespace ge::replay
