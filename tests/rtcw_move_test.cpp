// Tests: Return to Castle Wolfenstein's move's course and recorded scenarios
// (games/shooters_edge/rtcw/defs/rtcw_move_scenarios.hpp). The course lands a spawned player on its
// floor in either release's world (the capsule and the box), its ladder's faces say they are
// rungs, and each release's golden table, recorded from the game's own move
// (porting/parity/rtcw-move), has a line for every line the scripts write, in order, so a script
// changed without recording the table again fails here.
//
// ge:summary Tests of Return to Castle Wolfenstein's move's course and golden tables' shape
// ge:keywords rtcw rtcw-move scenarios course golden capsule ladder recording
// ge:skill classic testing
// test-links: ge_classic
#include <string>
#include <vector>

#include "check.hpp"
#include "golden.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move_scenarios.hpp"

using namespace ge::classic;

namespace {

void stand_still(void*, RtcwPlayerState&, RtcwMoveKeep&, RtcwMove&, const RtcwWorld&,
                 const RtcwMoveRules&) {}

}  // namespace

TEST(rtcw_move_course_lands_a_player_in_both_worlds) {
  std::string why;
  auto course = rtcw_move_course(&why);
  CHECK_MSG(course != nullptr, why);
  if (!course) return;
  const Vec3f mins{-kRtcwBoxHalf, -kRtcwBoxHalf, kRtcwBoxLow};
  const Vec3f maxs{kRtcwBoxHalf, kRtcwBoxHalf, kRtcwBoxHigh};
  for (const RtcwRelease r : {RtcwRelease::kSingle, RtcwRelease::kMulti}) {
    const RtcwWorld w = course->world(r);
    const RtcwTrace t =
        w.trace(w.ctx, {0, 0, 60}, mins, maxs, {0, 0, -60}, 0, kRtcwMaskPlayerSolid);
    CHECK(t.fraction < 1 && t.entity == kRtcwEntityWorld);
    CHECK(t.end.z > 24 && t.end.z < 24.25f);  // the box's foot an eighth over the floor
    CHECK(t.normal.z == 1);
    CHECK(w.contents(w.ctx, {-500, -500, -60}, 0) == kRtcwWater);
    CHECK(w.contents(w.ctx, {-500, 256, -60}, 0) == kRtcwSlime);
  }
  // The ladder's face, met walking at it, is a rung; the crate answers as its entity.
  const RtcwWorld w = course->world(RtcwRelease::kSingle);
  const RtcwTrace rung =
      w.trace(w.ctx, {1500, -384, 25}, mins, maxs, {1700, -384, 25}, 0, kRtcwMaskPlayerSolid);
  CHECK(rung.fraction < 1 && (rung.surface_flags & kRtcwSurfLadder) != 0);
  const RtcwTrace crate =
      w.trace(w.ctx, {1200, 544, 25}, mins, maxs, {1400, 544, 25}, 0, kRtcwMaskPlayerSolid);
  CHECK(crate.entity == kRtcwCourseCrate);
}

TEST(rtcw_move_golden_tables_have_a_line_for_every_scripted_line) {
  std::string why;
  auto course = rtcw_move_course(&why);
  CHECK_MSG(course != nullptr, why);
  if (!course) return;
  const struct {
    RtcwRelease release;
    const char* golden;
  } tables[] = {{RtcwRelease::kSingle, "tests/golden/rtcw_move_sp.txt"},
                {RtcwRelease::kMulti, "tests/golden/rtcw_move_mp.txt"}};
  for (const auto& table : tables) {
    const std::vector<std::string> lines = rtcw_move_recording(
        course->world(table.release), table.release, {nullptr, stand_still, nullptr});
    const auto rows = ge::test::golden_words(table.golden);
    CHECK_MSG(rows.size() == lines.size(),
              std::string(table.golden) + " has " + std::to_string(rows.size()) +
                  " lines and the scripts write " + std::to_string(lines.size()) +
                  "; next: porting/parity/rtcw-move/record.sh");
    for (size_t i = 0; i < rows.size() && i < lines.size(); ++i) {
      const std::string head = lines[i].substr(0, lines[i].find(' ', lines[i].find(' ') + 1));
      CHECK_MSG(rows[i].size() == 27 && rows[i][0] + " " + rows[i][1] == head,
                std::string(table.golden) + " line " + std::to_string(i) + " is not '" + head +
                    " ...'; next: porting/parity/rtcw-move/record.sh");
      if (rows[i].size() != 27 || rows[i][0] + " " + rows[i][1] != head) break;
    }
  }
}
