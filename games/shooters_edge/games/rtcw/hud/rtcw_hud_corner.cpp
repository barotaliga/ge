// The upper right corner's three lines, each asked for by its own setting: the newest snapshot, the
// frames a second and the level's clock, stacked in that order under a match's list of the side.
//
// ge:summary Return to Castle Wolfenstein's clock, frame rate and snapshot at the upper right
// ge:keywords rtcw hud rtcw_hud_corner cg_drawtimer cg_drawfps cg_drawsnapshot sudden-death
// ge:skill ui
// ge:test tests/rtcw_hud_corner_test.cpp
#include <string>

#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_parts.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_letters.hpp"

namespace shooters_edge::hud {

namespace {

constexpr float kRightEdge = 500, kRowHigh = 20, kDrop = 2;

std::string snapshot_line(const RtcwCorner& c) {
  std::string line = "time:";
  line += std::to_string(c.told_ms);
  line += " snap:";
  line += std::to_string(c.message);
  line += " cmd:";
  return line += std::to_string(c.command);
}

std::string clock_line(const RtcwHudInput& in) {
  if (in.match == nullptr || in.match->told == nullptr || !in.match->told->texts)
    return rtcw_clock(in.time - in.corner.begun);
  const int32_t left = rtcw_match_time_left(*in.match->told->texts, in.time);
  return left < 0 ? "Sudden Death" : rtcw_clock(left);
}

}  // namespace

void rtcw_hud_corner(const RtcwHudInput& in, float top, RtcwHudOps& out) {
  const auto row = [&](std::string line) {
    const float wide = float(line.size()) * kRtcwBigShaded.w;
    put_text(out, kRightEdge - wide, top + kDrop, kRtcwBigShaded, std::move(line), kRtcwWhite);
    out.back().side = RtcwHudOp::Side::right;
    top += kRowHigh;
  };
  if (in.on.snapshot) row(snapshot_line(in.corner));
  if (in.on.frame_rate) row(std::to_string(in.corner.frames) + "fps");
  if (in.on.timer) row(clock_line(in));
}

}  // namespace shooters_edge::hud
