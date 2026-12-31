// Tests: Return to Castle Wolfenstein's move's course and recorded scenarios
// (games/shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp). The course lands a spawned player
// on its floor in either release's world (the capsule and the box), its ladder's faces say they are
// rungs, and our move (games/shooters_edge/games/rtcw/defs/rtcw_move.hpp) writes every line of each
// release's golden table, recorded from the game's own move (porting/parity/rtcw-move).
//
// ge:summary Tests of Return to Castle Wolfenstein's move against its golden tables
// ge:keywords rtcw rtcw-move scenarios course golden capsule ladder recording
// ge:skill classic testing
// test-links: ge_classic
#include <string>
#include <vector>

#include "check.hpp"
#include "golden.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"

using namespace ge::classic;

namespace {

// Our move, the exertion voice kept across every scenario as the game keeps it for the process.
void ours_step(void* ctx, RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwMove& m,
               const RtcwWorld& world, const RtcwMoveRules& rules) {
  m.voice = static_cast<RtcwExertVoice*>(ctx);
  rtcw_move(ps, keep, m, world, rules);
}

// Every line of `ours` against the golden table `file`, the first difference named.
void match_golden(const std::vector<std::string>& ours, const std::string& file,
                  const std::string& record) {
  const auto rows = ge::test::golden_words(file.c_str());
  CHECK_MSG(rows.size() == ours.size(), file + " has " + std::to_string(rows.size()) +
                                            " lines and the scripts write " +
                                            std::to_string(ours.size()) +
                                            "; next: porting/parity/rtcw-move/record.sh " + record);
  size_t differ = 0;
  for (size_t i = 0; i < rows.size() && i < ours.size(); ++i) {
    std::string kept;
    for (const std::string& w : rows[i]) kept += (kept.empty() ? "" : " ") + w;
    if (kept == ours[i]) continue;
    if (differ++ != 0) continue;
    std::string why = file;
    why += " line " + std::to_string(i);
    why += " differs:\n  kept ";
    why += kept;
    why += "\n  ours ";
    why += ours[i];
    why += "\n  next: the first command since the line before it; step it by hand in both";
    CHECK_MSG(false, why);
  }
  CHECK_MSG(differ == 0, std::to_string(differ) + " lines differ in all");
}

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

TEST(rtcw_move_matches_the_games_own_single_player_move) {
  std::string why;
  auto course = rtcw_move_course(&why);
  CHECK_MSG(course != nullptr, why);
  if (!course) return;
  RtcwExertVoice voice;
  match_golden(rtcw_move_recording(course->world(RtcwRelease::kSingle), RtcwRelease::kSingle,
                                   {&voice, ours_step, nullptr}),
               "tests/golden/rtcw_move_sp.txt", "sp");
}

TEST(rtcw_move_matches_the_games_own_multiplayer_move) {
  std::string why;
  auto course = rtcw_move_course(&why);
  CHECK_MSG(course != nullptr, why);
  if (!course) return;
  RtcwExertVoice voice;
  match_golden(rtcw_move_recording(course->world(RtcwRelease::kMulti), RtcwRelease::kMulti,
                                   {&voice, ours_step, nullptr}),
               "tests/golden/rtcw_move_mp.txt", "mp");
}
