// THE WATCHED PLAYER'S RECORD over a recording a game keeps (`demo_status`; demo_playback.hpp
// draws it at `demo_status_x`, `demo_status_y`, in the demo clock's cells): what the game counts
// of each player as its recording plays (a QuakeWorld multiview demo's took, lost, kills, lives and
// quad runs: q1/client/qw_demo_status.hpp), drawn as a block of lines. A game keeps one by its
// client row's `demo_record` hook; a recording no game keeps one for draws none.
//
// ge:summary The seam for a game's record of the watched player in its recordings (demo_status)
// ge:keywords demo_status demo_record watched-player record status-lines demo_record_for
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_q1_demo_status_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/client/demo.hpp"

namespace shooters_edge::client {

// A line of the block: the section titles flagged `title`.
struct DemoStatusLine {
  std::string text;
  bool title = false;
};

class DemoRecord {
 public:
  virtual ~DemoRecord() = default;
  // One frame of `d`; a seek back or a new level starts it over.
  virtual void frame(const Demo& d) = 0;
  // The block's lines for the player the view rides in `d` (`con` gives the game's words).
  virtual std::vector<DemoStatusLine> lines(const Demo& d,
                                            const ge::console::Console& con) const = 0;
};

// A record of `d` kept by the game whose recording it is; null when none keeps one.
std::unique_ptr<DemoRecord> demo_record_for(const Demo& d);

}  // namespace shooters_edge::client
