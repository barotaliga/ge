// TWO VIEWS HELD TO THE EVENTS THEY SHARE (the sync's second evidence, sync.hpp).
//
// A TELLING event is one whose key a view shows once: a frag line with that score, a match's
// start. What comes back (an item, a door) fits many places and is left out. Two recordings of
// one match show the same telling events in the same order, and the offset between their clocks
// changes only slowly: a recording's own clock can run unevenly (a slow machine, a poor line: a
// real one lost 33 seconds over a 21 minute match, up to four parts in a hundred at a time). So
// no single offset is looked for. `follow` takes the longest CHAIN of shared telling events in
// which the offset never moves faster than `kClockPull` allows.
//
// WHETHER IT IS THE SAME MATCH is the chain's share of what each view saw happen in the stretch
// both cover. Two matches on one map share their countdown and their minute calls, which line up
// perfectly, so a count alone joins them; of all that happened, those are a small part. Over 44
// real recordings of ten matches the share was 0.87 and more for two of one match and 0.17 at
// most for two of different ones. Counted in MOMENTS (seconds holding an event): a score board
// of thirty lines at the end is one moment, not thirty.
//
// ge:summary Replay sync: the chain of events two views share, and whether they saw one match
// ge:keywords replay-merge sync events telling chain follow uneven-clock drift share moments
// ge:skill replay
// ge:test tests/replay_sync_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "replay/sync.hpp"

namespace ge::replay {

inline constexpr double kClockPull = 0.06;      // how fast an offset may move, a part of the time
inline constexpr double kSameMatchShare = 0.5;  // of the moments both had to see

// A view's events told apart by how often it shows their key.
struct Telling {
  std::vector<SyncEvent> once;  // by key
  std::vector<uint64_t> often;  // the keys shown more than once, sorted
};
Telling telling(const ViewTimeline& v);

// One event in both views, each in its own time.
struct Shared {
  int64_t mine_ms = 0, theirs_ms = 0;
};

struct Chain {
  std::vector<Shared> events;  // in time order
  int moments = 0;             // the chain's
  int needed = 0;              // what the view that saw less saw in the stretch both cover
  bool same_match() const {
    return static_cast<double>(moments) >= kSameMatchShare * static_cast<double>(needed);
  }
};

// The longest chain between two views; `bin_ms`: how far two views may show one event apart.
Chain follow(const ViewTimeline& mine, const Telling& my, const ViewTimeline& theirs,
             const Telling& their, int64_t bin_ms);

// The same question for two views already placed by their servers' clocks: the shared telling
// events that fall within a second of each other, against what both had to see.
Chain hold(const ViewTimeline& mine, const Telling& my, const ViewSync& me,
           const ViewTimeline& theirs, const Telling& their, const ViewSync& them);

}  // namespace ge::replay
