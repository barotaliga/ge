// SEVERAL VIEWS OF ONE MATCH ON ONE TIMELINE (`replay merge`; docs/replays.md § Merging views):
// old matches survive as one demo a player, each recording on its own clock, started when its
// player pressed record. Before they can play as one match, every view needs its OFFSET (what to
// add to its own time to get the match's), and a viewer needs to know WHERE that offset is
// proven, since an eye may switch only where both views are known to show the same moment.
//
// A game's reader gives each view as a `ViewTimeline`: no pictures, only what a sync can use.
// The evidence, in order of trust:
//
//   1 the server's clock   a view's packets may carry the server's time. Where they do, the
//                          offset is exact, and two such views are matched with no search.
//   2 shared events        things every view of a match sees at one moment: the match's start,
//                          a frag line, an item coming back, a door moving. The game gives each
//                          a key (the same key in every view). Those a view shows once are
//                          followed through the match (sync_events.hpp), so a recording whose
//                          own clock ran unevenly is placed too, and two views are of one match
//                          only when they share most of what both had to see.
//   3 players seen twice   one view's own player is an entity in another view. The two paths
//                          are slid against each other; the best fit refines the offset, and
//                          fits taken early and late in the match find drift between clocks.
//
// Two servers' clocks say nothing of each other, so views that carry one are held to their shared
// events as well: a view that saw another match is left unplaced however well its clock reads.
//
// THE TIMELINE is the server's clock when any view carries it, else the first view's own time
// (the next one's when no other view is of the first's match).
// Views are placed one at a time, each against those already placed; a view no evidence ties to
// the rest is left unplaced and said. A placed view's SPANS say where on the timeline its sync
// is confirmed and how surely (`confidence`, 0 to 1): a clock sample confirms the time round it,
// an event or a stretch of matched path likewise. `can_switch` is the viewer's question.
//
// ge:summary Replay sync: views of one match placed on one timeline by clock, events and paths
// ge:keywords replay-merge sync offset drift confidence span view timeline server-clock events
// ge:keywords paths sightings sync_views view_timeline view_sync can_switch match multi-view
// ge:skill replay
// ge:test tests/replay_sync_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ge::replay {

// The server's time as one of a view's packets carried it.
struct SyncClock {
  int64_t local_ms = 0;   // the view's own time
  int64_t server_ms = 0;  // the server's
};

// Something every view of the match sees at one moment. `key` is the game's: equal in every
// view for the same happening (a hash of "frag", the two players and their scores, say), and
// best when it happens once a match.
struct SyncEvent {
  int64_t local_ms = 0;
  uint64_t key = 0;
};

struct SyncPoint {
  int64_t local_ms = 0;
  float x = 0, y = 0, z = 0;  // the game's units
};

// A player's path as a view shows it: its own player's, or another's while it saw him. A hole
// of more than `kSyncPathBreakMs` between two points is a break (out of sight, dead, a dropped
// connection): nothing is read into it.
struct SyncPath {
  int32_t player = 0;
  float step = 0;  // the coordinates' grain in this view (an eighth of a unit, a whole unit)
  std::vector<SyncPoint> points;  // in time order
};
inline constexpr int64_t kSyncPathBreakMs = 1000;

// One view, as its game's reader gives it. Every list may be empty.
struct ViewTimeline {
  int32_t player = -1;               // whose eye it is (-1: unknown, or a spectator's)
  int64_t start_ms = 0, end_ms = 0;  // what it covers, in its own time
  std::vector<SyncClock> clock;
  std::vector<SyncEvent> events;
  std::vector<SyncPath> paths;  // its own player's and those it saw
};

enum class SyncMethod : uint8_t { none = 0, clock = 1, events = 2, paths = 3 };

// A stretch of the timeline where a view's sync is confirmed.
struct SyncSpan {
  int64_t from_ms = 0, to_ms = 0;  // on the timeline
  float confidence = 0;            // 0 to 1
  SyncMethod method = SyncMethod::none;
};

// A moment of a view's own time and the offset there.
struct SyncBend {
  int64_t local_ms = 0;
  int64_t offset_ms = 0;
};

// A view's place on the timeline: timeline = local + offset_ms + drift_ppm * local / 1e6. Where
// the view's clock ran unevenly no line holds: then `bends` say the offset along the way, straight
// between two of them and steady outside them, and the line is only the nearest to them.
struct ViewSync {
  bool placed = false;
  int64_t offset_ms = 0;
  double drift_ppm = 0;         // the view's clock against the timeline's, parts in a million
  std::vector<SyncBend> bends;  // in time order; empty: the line holds
  int64_t error_ms = 0;         // how far the evidence disagrees with itself (0: exact)
  SyncMethod method = SyncMethod::none;  // the best evidence that placed it
  int evidence = 0;                      // the clock samples, event pairs or path fits behind it
  std::vector<SyncSpan> spans;           // in time order, not overlapping
  std::string note;                      // why it was left unplaced, or what was odd
};

struct SyncOptions {
  int64_t event_bin_ms = 120;      // two views show one event at most this far apart
  int min_event_pairs = 3;         // fewer moments with a shared event place no view
  int64_t bend_ms = 100;           // a view this far off its line gets bends
  int64_t confirm_ms = 5000;       // a piece of evidence confirms this long each side of it
  int64_t path_search_ms = 2000;   // how far a path fit may move an offset found by events
  int64_t path_window_ms = 10000;  // the length of path one fit takes
  float path_close = 16;           // a fit is good when the paths lie this near (RMS, units);
                                   // never less than four of the coarser path's steps
};

// A view's time on the timeline.
int64_t to_timeline(const ViewSync& s, int64_t local_ms);

// A moment of the timeline in the view's own time: `to_timeline` turned round.
int64_t to_local(const ViewSync& s, int64_t timeline_ms);

// Every view placed (out[i] for views[i]). False when there is nothing to do (no view).
bool sync_views(std::span<const ViewTimeline> views, const SyncOptions& options,
                std::vector<ViewSync>& out);

// A view's confidence at a moment of the timeline (0 outside its spans).
float confidence_at(const ViewSync& s, int64_t timeline_ms);

// Whether a viewer may switch from one view's eye to another's at this moment: both cover it
// with a confidence of at least `floor`.
bool can_switch(const ViewSync& from, const ViewSync& to, int64_t timeline_ms, float floor);

}  // namespace ge::replay
