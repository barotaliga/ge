// RECORDINGS THAT BELONG TOGETHER, worked out once for a list (library_rows.hpp's `make_rows`, on
// the library's own thread), so a page asks of a row and pays nothing as the player types.
//
// COPIES are one match recorded more than once: by several players, or a file in two folders. The
// same map, mode, final scores and players (their plain names, whoever only watched left out),
// played within ten minutes of each other where both say when.
//
// A SERIES is matches one after another between the same two sides: two teams, or the two of a duel
// in either order, no more than forty-five minutes from one's end to the next's start. Only
// recordings that say when they were played are in one, never by the file's own time; two matches
// in a row share a player (every team may be called red). A match with copies counts once, by its
// best.
//
// ge:summary Recordings of one match, and matches of one series, grouped over a list
// ge:keywords recording-groups copies duplicates series map-score best-of same-match two-sides
// ge:keywords group_recordings
// ge:skill replay
// ge:test tests/replay_library_groups_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ge::replay {

struct Recording;

enum class GroupKind : uint8_t { copies, series };

struct RecordingGroup {
  GroupKind kind = GroupKind::copies;
  // Copies: the best first (everybody's view before one player's, then the larger file). A series:
  // as they were played.
  std::vector<uint32_t> rows;
  // A series: the two sides as the first recording writes them, and the maps each won.
  std::array<std::string, 2> sides;
  std::array<int32_t, 2> won{};
};

struct RecordingGroups {
  std::vector<RecordingGroup> all;
  // A row's place in `all`, -1 none. A match with copies has its series on every one of them.
  std::vector<int32_t> copies_of, series_of;
};

// What of a recording says which match it is: made with it, so grouping compares numbers alone.
struct MatchKey {
  uint64_t match = 0;                // 0: it says too little to tell
  uint64_t sides = 0;                // of its two sides, either way round; 0: not two
  std::array<std::string, 2> named;  // the sides in the key's own order, as the recording has them
  int32_t ahead = -1;                // which of them won; -1: neither, or not said
};
// `r`'s facts and text are in place.
MatchKey match_key(const Recording& r);

RecordingGroups group_recordings(std::span<const std::shared_ptr<const Recording>> list);

}  // namespace ge::replay
