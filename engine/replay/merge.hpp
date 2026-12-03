// SINGLE-VIEW DEMOS OF ONE MATCH MERGED INTO ONE SERIES (`replay merge`; docs/replays.md §
// Merging views): each view is read by its game into a replay file and a `ViewTimeline`
// (sync.hpp), the views of one level are placed on one timeline, and the lot is written as a
// demo series (series.hpp) of kind `views`:
//
//   entries   every view's replay file, whole and unchanged, level by level in the order the
//             levels were first given, a level's views in the order given
//   meta      `kind` = `views`, then a line an entry: `view.<n>` (the level it belongs to, its
//             player, whether it was placed, its offset, drift, error, method and evidence) and
//             `sync.<n>` (its confirmed spans on the level's timeline, each with its confidence)
//
// The sync lives in the series' meta, not in a track, so every entry stays the very file its
// game's reader made and a split gives those files back. A player that opens the series reads
// the meta once (`read_views`), plays any entry as the eye, and offers another entry's eye only
// where `can_switch` says both are confirmed; where a view is unplaced or unconfirmed its eye
// stays out of reach. Gaps stay gaps.
//
// THE GAME'S HALF is a `ViewReader`: whether a file is its own, and the file read into a replay
// file, the level it shows and what a sync can use. The engine never reads a track's contents.
//
// ge:summary Replay merge: single-view demos of a match synced and kept as one series of views
// ge:keywords replay-merge merge views series geds sync meta view_reader merge_views read_views
// ge:keywords merged_views view_entry level timeline offset spans multi-view
// ge:skill replay
// ge:test tests/replay_merge_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/series.hpp"
#include "replay/sync.hpp"

namespace ge::replay {

inline constexpr std::string_view kSeriesKindViews = "views";

// One view as its game read it.
struct ReadView {
  std::vector<uint8_t> ged;  // the view as a replay file
  std::string level;         // what tells one level of the match from another (the map's name)
  ViewTimeline timeline;
};

// A game's half.
struct ViewReader {
  // Whether this game reads the file (a demo in its own format, or a replay file it made).
  bool (*mine)(std::span<const uint8_t> file) = nullptr;
  // The file's levels in play order, a view each (a recording kept across a map change holds
  // several); each view's replay file is packed by the game as it packs any recording.
  bool (*read)(std::span<const uint8_t> file, std::vector<ReadView>& out,
               std::string& error) = nullptr;
};

// A file to merge.
struct MergeInput {
  std::string name;  // the entry's name (the file's, without its extension); a file of several
                     // levels names its entries `<name>-<level>`
  std::span<const uint8_t> bytes;
};

// One entry of a merged series.
struct ViewEntry {
  std::string name;
  int level = 0;        // which of the series' levels it shows, from 0
  int32_t player = -1;  // whose eye
  ViewSync sync;        // on its level's timeline
};

struct MergedViews {
  std::vector<std::string> levels;  // in the series' order
  std::vector<ViewEntry> views;     // one an entry, in the series' order
};

// The inputs read by the first of `readers` that takes each, synced level by level and written
// as a series onto `out`. `title` is the series' title ("" for none). False with the reason
// when an input is no reader's or cannot be read (the error names it), or there is none.
bool merge_views(std::span<const MergeInput> inputs, std::span<const ViewReader> readers,
                 const SyncOptions& options, std::string_view title, std::vector<uint8_t>& out,
                 MergedViews& merged, std::string& error);

// A merged series' sync read back from its meta. False (with `error`) when the series is not
// one of views or its lines are damaged.
bool read_views(const SeriesView& series, MergedViews& out, std::string& error);

}  // namespace ge::replay
