// Return to Castle Wolfenstein's connection graph (games/rtcw/hud/rtcw_hud_connection.hpp): where
// the graph stands, and the notice and the plug when the server stopped answering.
//
// ge:summary Tests of Return to Castle Wolfenstein's connection graph and interrupted notice
// ge:keywords test rtcw rtcw_hud_connection lag-graph connection-interrupted
// ge:skill testing ui
#include "shooters_edge/games/rtcw/hud/rtcw_hud_connection.hpp"

#include <algorithm>

#include "check.hpp"

namespace {

namespace hud = shooters_edge::hud;
using Op = hud::RtcwHudOp;

ge::gen3::LagMemory a_line_with_a_loss() {
  ge::gen3::LagMemory m;
  for (int i = 0; i < 60; ++i) ge::gen3::lag_frame(m, i % 2 ? 40 : -40);
  for (int i = 0; i < 60; ++i) ge::gen3::lag_snapshot(m, i == 50 ? ge::gen3::kLagLost : 90);
  return m;
}

TEST(the_graph_stands_at_the_right_above_the_corner) {
  hud::RtcwHudOps ops;
  hud::rtcw_hud_connection(a_line_with_a_loss(), {.time = 5000}, ops);
  CHECK(ops.size() > 48);
  for (const Op& op : ops) {
    CHECK(op.side == Op::Side::right);
    // The newest packet stands one column past the square until the next comes.
    CHECK(op.at.x >= 585 && op.at.x + op.at.w <= 585 + 49.01F);
    CHECK(op.at.y >= 339.99F && op.at.y + op.at.h <= 340 + 48.01F);
  }
  const auto lost = std::ranges::count_if(ops, [](const Op& op) {
    return op.kind == Op::Kind::fill && op.tint.r == 1 && op.tint.g == 0 && op.tint.b == 0;
  });
  CHECK(lost == 1);
}

TEST(with_the_graph_off_nothing_is_drawn_until_the_server_is_silent) {
  hud::RtcwHudOps ops;
  hud::rtcw_hud_connection({}, {.graph = false}, ops);
  CHECK(ops.empty());
  bool words = false, plug = false;
  for (int32_t t = 0; t < 2048; t += 128) {  // the plug blinks
    ops.clear();
    hud::rtcw_hud_connection({}, {.time = t, .graph = false, .interrupted = true}, ops);
    for (const Op& op : ops) {
      if (op.kind == Op::Kind::letters)
        words = op.text == "Connection Interrupted" && op.at.y == 100 && op.shadow == 2;
      if (op.kind == Op::Kind::picture) plug = op.at.x == 568 && op.at.y == 428;
    }
  }
  CHECK(words && plug);
}

}  // namespace
