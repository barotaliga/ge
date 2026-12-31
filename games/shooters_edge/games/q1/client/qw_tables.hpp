// THE TABLES A QUAKEWORLD SERVER PRINTS WHEN A MATCH ENDS, a line at a time, into the match just
// ended: what a recording older than the hidden statistics (ktx_stats.hpp) tells of its players.
// They grew over the years, and every form of them is read:
//
//   | Line | What it tells |
//   | --- | --- |
//   | `[dr] D11.Thresh  21 (-4)`           | the score and the rank: the score less the deaths |
//   | `name: 57 (37) 2 . 74.7%`            | the team kills after it; the efficiency |
//   | `Wp: lg36.3% (86/237) rl45.0% sg50.4% (520)` | accuracy; hits and shots, or the damage |
//   | `Wp:lg23.1% rl13`                    | with no percent, a launcher's direct hits |
//   | `RL skill: ad:78.2 dh:6`             | the direct hits |
//   | `Armr&mhs: ga:1 ya:2 ra:3 mh:4`, `Powerups: Q:1 P:0 R:0` | what he took |
//   | `RL: Took:5 Killed:3 Dropped:2 Xfer:1` | a gun taken new, its bearers killed, left, handed on
//   | | `Damage: Tkn:1 Gvn:2 Tm:3 Self:4 ToDie:5` | the damage | | `Time: Quad:29`, `Time:
//   Control:120 (20%)` | seconds | | `Streaks: Frags:7 QuadRun:3`, `SpawnFrags: 4`, `Speed:
//   max:900.1 average:300.2` | the rest |
//
// The lines under a player's are his until the next player's; a team's own are not read. The damage
// of `Damage: Taken:1.0 Given:2.0`, an older mod's, is left out: nothing says whether it is what
// the victim lost or what the blow was worth.
//
// ge:summary The closing tables a QuakeWorld server prints, read into the match's rows
// ge:keywords quakeworld player-statistics wp accuracy rank efficiency friendkills armors streaks
// ge:keywords closing-table demo-metadata kmod ktpro ktx
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#pragma once

#include <cstddef>
#include <string_view>

#include "shooters_edge/client/demos/demo_metadata.hpp"

namespace shooters_edge::client {

class QwTables {
 public:
  // The next line, in plain letters, printed after `m` ended.
  void line(DemoGather& g, GatherMatch& m, std::string_view plain);
  // Another match's.
  void clear() { of_ = kNobody; }

 private:
  static constexpr size_t kNobody = static_cast<size_t>(-1);
  size_t of_ = kNobody;  // whose lines these are: into the match's rows
};

}  // namespace shooters_edge::client
