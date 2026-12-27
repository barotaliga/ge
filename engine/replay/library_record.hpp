// A PLAYER'S OWN MATCHES: whether a recording has the player in it, how it went, and the sums of
// all of them by map and by opponent.
//
// THE PLAYER goes by names, as many as he has used, compared as a search reads letters (small, no
// accents, no decoration): a name is his when it is the same whole.
//
// HOW IT WENT. Between sides, his side's score against the best of the others; with everybody for
// himself, his own against the best of the others. Level is a draw. Watching is not playing.
//
// ge:summary A player's own recordings: won, lost, drawn, by map and by opponent
// ge:keywords my-matches own-matches won lost drawn win-rate record by-map by-opponent frags
// ge:keywords my_record player-names
// ge:skill replay
// ge:test tests/replay_library_record_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "replay/library_rows.hpp"

namespace ge::replay {

// `played`: his, and the recording does not say the scores.
enum class MatchResult : uint8_t { not_mine, played, won, lost, drew };

// The names a player goes by, and how each recording of a list went for him.
class MyMatches {
 public:
  // `plain`: how the game reads a decorated name; none: as it stands.
  void set_names(std::span<const std::string> names, const PlainName& plain = {});
  const std::vector<std::string>& names() const { return names_; }  // in plain letters

  MatchResult result(const Recording& r) const;
  // Every row's; empty when he has no name. Worked out once for a list and good until the next.
  std::span<const MatchResult> over(const RecordingRows& rows) const;

 private:
  std::vector<std::string> names_;
  mutable std::vector<MatchResult> laid_;
  mutable const RecordingRows* laid_over_ = nullptr;
  mutable uint64_t laid_list_ = 0;
};

struct RecordLine {
  std::string name;  // a map, or an opponent as the newest recording writes him
  int32_t won = 0, lost = 0, drawn = 0;
  int64_t frags = 0, deaths = 0;  // of the recordings that say them
  int32_t matches = 0;            // with those whose scores are not said
};
struct MyRecord {
  RecordLine total;
  std::vector<RecordLine> maps, opponents;  // most played first; an opponent is the other side
};
// Over the whole list, or the rows of `among` alone. A match recorded more than once counts once.
MyRecord my_record(const RecordingRows& rows, const MyMatches& me);
MyRecord my_record(const RecordingRows& rows, const MyMatches& me, std::span<const uint32_t> among);

}  // namespace ge::replay
