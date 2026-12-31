// ge:summary Return to Castle Wolfenstein's connection graph laid on its HUD's field
// ge:keywords rtcw rtcw_hud_connection lag-mark plug-place
// ge:skill ui net
// ge:test tests/rtcw_hud_connection_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_hud_connection.hpp"

#include "gen3/screen_field.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

#include <vector>

namespace shooters_edge::hud {

namespace {

constexpr float kGraphX = 585, kGraphY = 340;
constexpr float kPlugX = 568, kPlugY = 428;

RtcwHudOp drawn(const ge::gen3::LagMark& mark) {
  RtcwHudOp op;
  op.at = {mark.at.x, mark.at.y, mark.at.w, mark.at.h};
  op.tint = {mark.tint.r, mark.tint.g, mark.tint.b, mark.tint.a};
  if (mark.side == ge::gen3::FieldSide::right) op.side = RtcwHudOp::Side::right;
  switch (mark.kind) {
    case ge::gen3::LagMark::Kind::picture:
      op.name = mark.text;
      break;
    case ge::gen3::LagMark::Kind::bar:
      op.kind = RtcwHudOp::Kind::fill;
      break;
    case ge::gen3::LagMark::Kind::words:
      op.kind = RtcwHudOp::Kind::letters;
      op.text = rtcw_say(mark.text);
      op.at.x = (ge::gen3::kFieldWide - op.at.w * float(op.text.size())) / 2;
      op.shadow = 2;
      break;
  }
  return op;
}

}  // namespace

void rtcw_hud_connection(const ge::gen3::LagMemory& kept, const ge::gen3::LagShown& shown,
                         RtcwHudOps& out) {
  ge::gen3::LagLook look;
  look.x = kGraphX;
  look.y = kGraphY;
  std::vector<ge::gen3::LagMark> marks;
  ge::gen3::lag_graph(kept, look, shown, marks);
  for (const ge::gen3::LagMark& mark : marks) {
    RtcwHudOp& op = out.emplace_back(drawn(mark));
    if (op.name == look.plug) op.at.x = kPlugX, op.at.y = kPlugY;
  }
}

}  // namespace shooters_edge::hud
