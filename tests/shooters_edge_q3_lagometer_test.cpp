// Tests: Quake III Arena's lagometer laid out (games/shooters_edge/q3/hud/q3_lagometer.cpp): the
// frame row's yellow and blue bars, the snapshot row's green, yellow and red, the newest at the
// right a screen column each, the rings wrapping, and the interrupted notice.
//
// ge:summary Tests: Quake III Arena's lagometer: bars by sample, colours, columns, the notice
// ge:keywords test q3 lagometer q3_lagometer_layout q3_lag_frame q3_lag_snapshot rings
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_lagometer_test.cpp
#include <algorithm>
#include <iterator>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/hud/q3_lagometer.hpp"

namespace {

namespace hud = shooters_edge::hud;
using Kind = hud::Q3HudOp::Kind;
using Ops = std::vector<hud::Q3HudOp>;

Ops lay(const hud::Q3LagMemory& m, const hud::Q3LagInput& in = {}) {
  Ops ops;
  hud::q3_lagometer_layout(m, in, ops);
  return ops;
}
Ops bars(const Ops& ops) {
  Ops out;
  std::copy_if(ops.begin(), ops.end(), std::back_inserter(out),
               [](const hud::Q3HudOp& o) { return o.kind == Kind::fill; });
  return out;
}

TEST(an_empty_memory_draws_the_graphs_square_and_nothing_on_it) {
  const Ops ops = lay({});
  CHECK(ops.size() == 1 && ops[0].name == "lagometer");
  CHECK(ops[0].x == 592 && ops[0].y == 432 && ops[0].w == 48 && ops[0].h == 48);
  hud::Q3LagInput off;
  off.graph = false;
  CHECK(lay({}, off).empty());
}

TEST(a_frame_ahead_stands_yellow_one_short_hangs_blue_each_capped_at_a_third) {
  hud::Q3LagMemory m;
  hud::q3_lag_frame(m, 150);   // third from the right
  hud::q3_lag_frame(m, -75);   // second
  hud::q3_lag_frame(m, 1000);  // the newest
  const Ops b = bars(lay(m));
  CHECK(b.size() == 3);
  if (b.size() != 3) return;
  // The newest lies one column past the right edge; each older one a column left.
  CHECK(b[0].x == 640 && b[0].w == 1 && b[0].h == 16 && b[0].y == 432);  // capped
  CHECK(b[0].tint.r == 1 && b[0].tint.g == 1 && b[0].tint.b == 0);
  CHECK(b[1].x == 639 && b[1].y == 448 && b[1].h == 4 && b[1].tint.b == 1 && b[1].tint.r == 0);
  CHECK(b[2].x == 638 && b[2].h == 8 && b[2].y == 440);
}

TEST(a_snapshot_is_green_by_its_ping_yellow_when_held_back_and_red_when_lost) {
  hud::Q3LagMemory m;
  hud::q3_lag_snapshot(m, 450);
  hud::q3_lag_snapshot(m, 90, true);
  hud::q3_lag_snapshot(m, hud::kQ3LagLost);
  hud::q3_lag_snapshot(m, 5000);
  const Ops b = bars(lay(m));
  CHECK(b.size() == 4);
  if (b.size() != 4) return;
  CHECK(b[0].h == 24 && b[0].y == 456 && b[0].tint.g == 1 && b[0].tint.r == 0);  // capped
  CHECK(b[1].h == 24 && b[1].tint.r == 1 && b[1].tint.g == 0 && b[1].x == 639);
  CHECK(b[2].h == 2.4F && b[2].tint.r == 1 && b[2].tint.g == 1);
  CHECK(b[3].h == 12 && b[3].y == 468 && b[3].x == 637 && b[3].tint.g == 1 && b[3].tint.r == 0);
}

TEST(a_bar_is_a_screen_column_and_the_rings_keep_the_newest) {
  hud::Q3LagMemory m;
  for (int i = 0; i < 300; ++i) hud::q3_lag_frame(m, i + 1);  // well past the ring's size
  hud::Q3LagInput in;
  in.columns = 96;  // a 1280-wide screen: two columns a unit
  const Ops b = bars(lay(m, in));
  CHECK(b.size() == 96);
  if (b.size() != 96) return;
  CHECK(b[0].w == 0.5F && b[1].x == 639.5F && b[95].x == 640 - 47.5F);
  CHECK(b[0].h == 16 && b[95].h == 205 * 16.0F / 300);  // the newest 300, the oldest shown 205
}

TEST(a_connection_that_stops_answering_says_so_and_blinks_a_plug) {
  hud::Q3LagInput in;
  in.interrupted = true;
  in.graph = false;
  in.time = 1024;  // the plug's shown half
  Ops ops = lay({}, in);
  CHECK(ops.size() == 2);
  if (ops.size() != 2) return;
  CHECK(ops[0].text == "Connection Interrupted" && ops[0].y == 100 && ops[0].x == 320 - 176);
  CHECK(ops[1].name == "gfx/2d/net" && ops[1].x == 592 && ops[1].y == 432);
  in.time = 1024 + 512;
  CHECK(lay({}, in).size() == 1);
  // With the graph, and a client that does not predict.
  in.graph = true;
  in.no_prediction = true;
  ops = lay({}, in);
  CHECK(ops.size() == 3 && ops[1].text == "snc" && ops[1].x == 592 && ops[1].y == 432);
}

}  // namespace
