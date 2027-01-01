// Tests: the connection's graph (kits/gen3/lag_graph.cpp): the frame row's yellow and blue bars,
// the snapshot row's green, yellow and red, the newest at the right a screen column each, the
// rings wrapping, the interrupted notice, the square where the game puts it, and a join's packets
// fed into the rings.
//
// ge:summary Tests: the connection's graph: bars by sample, colours, columns, the notice, the feed
// ge:keywords test gen3 lag-graph lagometer lag_graph lag_frame lag_snapshot lag-feed rings
// ge:skill gen3 testing
// ge:test tests/gen3_lag_graph_test.cpp
#include <algorithm>
#include <iterator>
#include <vector>

#include "check.hpp"
#include "gen3/lag_graph.hpp"

namespace {

namespace g3 = ge::gen3;
using Kind = g3::LagMark::Kind;
using Marks = std::vector<g3::LagMark>;

Marks lay(const g3::LagMemory& m, const g3::LagShown& in = {}, const g3::LagLook& look = {}) {
  Marks marks;
  g3::lag_graph(m, look, in, marks);
  return marks;
}
Marks bars(const Marks& marks) {
  Marks out;
  std::copy_if(marks.begin(), marks.end(), std::back_inserter(out),
               [](const g3::LagMark& o) { return o.kind == Kind::bar; });
  return out;
}

TEST(an_empty_memory_draws_the_graphs_square_and_nothing_on_it) {
  const Marks ops = lay({});
  CHECK(ops.size() == 1 && ops[0].text == "lagometer");
  CHECK(ops[0].at.x == 592 && ops[0].at.y == 432 && ops[0].at.w == 48 && ops[0].at.h == 48);
  g3::LagShown off;
  off.graph = false;
  CHECK(lay({}, off).empty());
}

TEST(a_frame_ahead_stands_yellow_one_short_hangs_blue_each_capped_at_a_third) {
  g3::LagMemory m;
  g3::lag_frame(m, 150);   // third from the right
  g3::lag_frame(m, -75);   // second
  g3::lag_frame(m, 1000);  // the newest
  const Marks b = bars(lay(m));
  CHECK(b.size() == 3);
  if (b.size() != 3) return;
  // The newest lies one column past the right edge; each older one a column left.
  CHECK(b[0].at.x == 640 && b[0].at.w == 1 && b[0].at.h == 16 && b[0].at.y == 432);  // capped
  CHECK(b[0].tint.r == 1 && b[0].tint.g == 1 && b[0].tint.b == 0);
  CHECK(b[1].at.x == 639 && b[1].at.y == 448 && b[1].at.h == 4 && b[1].tint.b == 1 &&
        b[1].tint.r == 0);
  CHECK(b[2].at.x == 638 && b[2].at.h == 8 && b[2].at.y == 440);
}

TEST(a_snapshot_is_green_by_its_ping_yellow_when_held_back_and_red_when_lost) {
  g3::LagMemory m;
  g3::lag_snapshot(m, 450);
  g3::lag_snapshot(m, 90, true);
  g3::lag_snapshot(m, g3::kLagLost);
  g3::lag_snapshot(m, 5000);
  const Marks b = bars(lay(m));
  CHECK(b.size() == 4);
  if (b.size() != 4) return;
  CHECK(b[0].at.h == 24 && b[0].at.y == 456 && b[0].tint.g == 1 && b[0].tint.r == 0);  // capped
  CHECK(b[1].at.h == 24 && b[1].tint.r == 1 && b[1].tint.g == 0 && b[1].at.x == 639);
  CHECK(b[2].at.h == 2.4F && b[2].tint.r == 1 && b[2].tint.g == 1);
  CHECK(b[3].at.h == 12 && b[3].at.y == 468 && b[3].at.x == 637 && b[3].tint.g == 1 &&
        b[3].tint.r == 0);
}

TEST(a_bar_is_a_screen_column_and_the_rings_keep_the_newest) {
  g3::LagMemory m;
  for (int i = 0; i < 300; ++i) g3::lag_frame(m, i + 1);  // well past the ring's size
  g3::LagShown in;
  in.columns = 96;  // a 1280-wide screen: two columns a unit
  const Marks b = bars(lay(m, in));
  CHECK(b.size() == 96);
  if (b.size() != 96) return;
  CHECK(b[0].at.w == 0.5F && b[1].at.x == 639.5F && b[95].at.x == 640 - 47.5F);
  CHECK(b[0].at.h == 16 &&
        b[95].at.h == 205 * 16.0F / 300);  // the newest 300, the oldest shown 205
}

TEST(a_connection_that_stops_answering_says_so_and_blinks_a_plug) {
  g3::LagShown in;
  in.interrupted = true;
  in.graph = false;
  in.time = 1024;  // the plug's shown half
  Marks ops = lay({}, in);
  CHECK(ops.size() == 2);
  if (ops.size() != 2) return;
  CHECK(ops[0].text == "Connection Interrupted" && ops[0].at.y == 100 && ops[0].at.x == 320 - 176);
  CHECK(ops[1].text == "gfx/2d/net" && ops[1].at.x == 592 && ops[1].at.y == 432);
  in.time = 1024 + 512;
  CHECK(lay({}, in).size() == 1);
  // With the graph, and a client that does not predict.
  in.graph = true;
  in.no_prediction = true;
  ops = lay({}, in);
  CHECK(ops.size() == 3 && ops[1].text == "snc" && ops[1].at.x == 592 && ops[1].at.y == 432);
}

TEST(the_square_and_its_pictures_are_the_games_own) {
  g3::LagMemory m;
  g3::lag_snapshot(m, 90);
  g3::LagShown in;
  in.interrupted = true;
  const Marks marks = lay(m, in, {592, 280, "graph", "plug"});
  CHECK(marks.size() == 4);
  if (marks.size() != 4) return;
  CHECK(marks[0].text == "graph" && marks[0].at.y == 280 && marks[0].side == g3::FieldSide::right);
  CHECK(marks[1].at.y + marks[1].at.h == 328);
  CHECK(marks[2].at.y == 100 && marks[2].side == g3::FieldSide::middle);  // the words stay put
  CHECK(marks[3].text == "plug" && marks[3].at.y == 280);
}

TEST(a_joins_packets_and_frames_fill_the_rings) {
  ge::hud::NetHistory net;
  ge::hud::net_arrived(net, 40);  // before this level: left out
  g3::LagFeed feed;
  feed.restart(&net, 1000, 5.0);
  ge::hud::net_lost(net, 1);
  ge::hud::net_arrived(net, 60);
  feed.frame(net, 1050, true, 5.05);
  CHECK(feed.memory.snapshot_count == 2);
  CHECK(feed.memory.snapshots[0] == g3::kLagLost && feed.memory.snapshots[1] == 60);
  CHECK(!feed.memory.held_back[0] && feed.memory.held_back[1]);
  CHECK(feed.memory.frames[0] == -50);  // one snapshot's time behind it as it comes
  feed.frame(net, 1050, true, 5.12);    // the next is 20 ms late
  CHECK(feed.memory.snapshot_count == 2 && feed.memory.frames[1] == 20);
  ge::hud::net_choked(net, 1);  // the wait is told of the packet after it: no snapshot of its own
  ge::hud::net_arrived(net, 62);
  feed.frame(net, 1100, true, 5.125);
  CHECK(feed.memory.snapshot_count == 3 && feed.memory.snapshots[2] == 62);
  CHECK(feed.memory.held_back[2]);
  feed.frame({}, 1050, false, 5.13);  // another join's history: begun again
  CHECK(feed.memory.snapshot_count == 0 && feed.memory.frame_count == 1);
}

}  // namespace
