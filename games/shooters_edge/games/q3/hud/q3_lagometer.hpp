// QUAKE III ARENA'S LAGOMETER: the connection's graph every game on its technology shares
// (gen3/lag_graph.hpp) at the lower right of the field, as this HUD's own list of things drawn
// (q3_hud.hpp).
//
// ge:summary Quake III Arena's lagometer: the shared connection graph as this HUD's draws
// ge:keywords q3 lagometer lag-graph q3_lagometer_layout connection-interrupted
// ge:skill ui shooter net
// ge:test tests/gen3_lag_graph_test.cpp
#pragma once

#include <vector>

#include "gen3/lag_graph.hpp"
#include "shooters_edge/games/q3/hud/q3_hud.hpp"

namespace shooters_edge::hud {

// The lagometer added to `out` in drawing order.
inline void q3_lagometer_layout(const ge::gen3::LagMemory& m, const ge::gen3::LagShown& in,
                                std::vector<Q3HudOp>& out) {
  using Kind = ge::gen3::LagMark::Kind;
  std::vector<ge::gen3::LagMark> marks;
  ge::gen3::lag_graph(m, {}, in, marks);
  for (const ge::gen3::LagMark& mark : marks) {
    Q3HudOp& op = out.emplace_back();
    op.kind = mark.kind == Kind::bar     ? Q3HudOp::Kind::fill
              : mark.kind == Kind::words ? Q3HudOp::Kind::text
                                         : Q3HudOp::Kind::picture;
    op.x = mark.at.x, op.y = mark.at.y, op.w = mark.at.w, op.h = mark.at.h;
    op.tint = {mark.tint.r, mark.tint.g, mark.tint.b, mark.tint.a};
    op.anchor = mark.side == ge::gen3::FieldSide::middle ? Q3Anchor::centre : Q3Anchor::right;
    op.shadow = mark.kind == Kind::words;
    (mark.kind == Kind::words ? op.text : op.name) = mark.text;
  }
}

}  // namespace shooters_edge::hud
