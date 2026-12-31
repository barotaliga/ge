// The upper right corner (games/rtcw/hud/rtcw_hud_corner.cpp): which lines stand there, in what
// order, and the clock of the campaign and of a match.
//
// ge:summary Tests of Return to Castle Wolfenstein's clock, frame rate and snapshot lines
// ge:keywords test rtcw rtcw_hud_corner cg_drawtimer cg_drawfps cg_drawsnapshot time-left
// ge:skill testing ui
#include <memory>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"

namespace {

namespace hud = shooters_edge::hud;

struct Corner {
  hud::RtcwHudInput in;
  hud::RtcwHudOps ops;
  Corner() {
    in.time = 95000;
    in.corner = {.told_ms = 94950, .message = 12, .command = 7, .begun = 30000, .frames = 72};
  }
  void draw(float top = 0) {
    ops.clear();
    hud::rtcw_hud_corner(in, top, ops);
  }
};

}  // namespace

TEST(the_corner_is_empty_until_asked_for) {
  Corner c;
  c.draw();
  CHECK(c.ops.empty());
}

TEST(the_corners_lines_stack_in_their_order) {
  Corner c;
  c.in.on.timer = c.in.on.frame_rate = c.in.on.snapshot = true;
  c.draw(18);
  CHECK(c.ops.size() == 3);
  CHECK(c.ops[0].text == "time:94950 snap:12 cmd:7" && c.ops[0].at.y == 20);
  CHECK(c.ops[1].text == "72fps" && c.ops[1].at.y == 40);
  CHECK(c.ops[2].text == "1:05" && c.ops[2].at.y == 60);
  for (const hud::RtcwHudOp& op : c.ops) CHECK(op.at.x + float(op.text.size()) * op.at.w == 500);
}

TEST(a_matchs_clock_counts_down_to_sudden_death) {
  auto texts = std::make_shared<hud::RtcwMatchTexts>();
  texts->limit_minutes = 2;
  texts->begun = 30000;
  hud::RtcwMatchTold told;
  told.texts = texts;
  hud::RtcwMatchNow now;
  now.told = &told;
  Corner c;
  c.in.match = &now;
  c.in.on.timer = true;
  c.draw();
  CHECK(c.ops.size() == 1 && c.ops[0].text == "0:55");
  c.in.time = 151000;
  c.draw();
  CHECK(c.ops.size() == 1 && c.ops[0].text == "Sudden Death");
}
