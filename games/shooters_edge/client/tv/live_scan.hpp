// A LIVE MATCH SCANNED AS IT COMES (docs/replays.md § Action replays): a second reader over the
// bytes a broadcast has grown the demo by, always at the newest frame, a little ahead of the
// picture. It finds the match's moments by the rules a finished recording's are found with
// (demo_scan.hpp's DemoScanner, match_highlights.hpp), each handed out once when it can no longer
// change, and works out autotrack's cuts just before the picture reaches them.
//
// The bytes stay the watched demo's: each `read` borrows them and gives them back.
//
// ge:summary A live match's newest frames scanned for its moments and for autotrack's cuts
// ge:keywords live tv scan moments live_scan moment-feed autotrack edge newest-frame broadcast
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_replays_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "replay/moment_feed.hpp"
#include "shooter/match_highlights.hpp"
#include "shooters_edge/client/demos/demo_autotrack.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

// How far behind the newest frame autotrack decides, s: what it can look ahead by, and less than
// the picture runs behind (replay::LiveSettings::lag_s), so a cut is made before it is shown.
inline constexpr double kLiveTrackLookS = 1.5;

class LiveScan {
 public:
  // `opened`: the demo as the broadcast opened it. Its bytes are not kept.
  explicit LiveScan(const Demo& opened);
  LiveScan(const LiveScan&) = delete;
  LiveScan& operator=(const LiveScan&) = delete;

  // What `bytes` (the watched demo's, grown) holds past what was read. `ended`: no more will come.
  void read(std::vector<uint8_t>& bytes, bool ended);

  double edge_s() const { return run_.timeline.t; }    // the newest frame's place on the timeline
  double level_s() const { return level_s_; }          // where the level on began
  double clock_offset_s() const { return offset_s_; }  // the timeline less the game's own clock
  const DemoScan& scan() const { return scanner_.out; }
  const std::vector<ge::replay::Highlight>& moments() const { return feed_.list(); }
  std::vector<ge::replay::Highlight> take_settled() { return feed_.take_settled(); }
  const AutotrackPlan& plan() const { return planner_.plan(); }

 private:
  struct Sample {
    double at = 0;
    std::array<ge::shooter::TrackPlayer, ge::shooter::kMatchSlots> players;
  };

  Timedemo run_;
  DemoScanner scanner_;
  ge::replay::MomentFeed<ge::shooter::MatchKill> feed_;
  size_t kills_taken_ = 0;
  double level_s_ = 0, offset_s_ = 0;
  bool stopped_ = false;  // a frame did not read: the match is watched on, with no more moments
  bool finished_ = false;
  ge::shooter::AutotrackPlanner planner_;
  std::array<int32_t, ge::shooter::kMatchSlots> items_{};
  std::deque<Sample> samples_;  // not decided yet
  double next_sample_s_ = 0;
};

}  // namespace shooters_edge::client
