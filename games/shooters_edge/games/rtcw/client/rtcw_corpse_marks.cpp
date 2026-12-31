// Bones of the campaign's characters and a match's players (rtcw_corpse_marks.hpp).
//
// ge:summary The poses a figure's bones are found from, and the marks of those not like a person
// ge:keywords rtcw ragdoll corpse-marks loper bending-poses
// ge:skill assets
// ge:test tests/rtcw_looks_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_corpse_marks.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

// Half a man on his two hands: no legs, the machine that keeps him going where they were.
constexpr std::string_view kLoper = R"(ragdoll-marks 1
name rtcw-loper
pose -
height 66
forward 1 0 0
stands no
part trunk    -        body       - flesh   3 12 0       4 30 0
part engine   trunk    limb       - machine 3 8 0        3 -14 0 strong 3 flex -10 10 side -10 10
part neck     trunk    neck       - flesh   4 28 0       5 31.5 0
part head     neck     head       - flesh   5 31.5 0     7 40 0
part arm.l    trunk    upper_arm  l flesh   1.5 21 -15   1.6 4 -18.7 flex -70 70 side -30 60
part fore.l   arm.l    forearm    l flesh   1.6 4 -18.7  1.9 -15.5 -20.3 flex -20 100
part hand.l   fore.l   hand       l flesh   1.9 -15.5 -20.3  9 -22 -23
part arm.r    trunk    upper_arm  r flesh   1 20 15      -0.9 3.2 17.8 flex -70 70 side -30 60
part fore.r   arm.r    forearm    r flesh   -0.9 3.2 17.8  1.9 -16 19.8 flex -20 100
part hand.r   fore.r   hand       r flesh   1.9 -16 19.8  9 -22 23
)";

constexpr int32_t kClipSteps = 4;  // the moments of a clip the bones are found from

// The clip most like standing at rest.
size_t resting(const gc::RtcwAnimTable& table) {
  for (const std::string_view name : {"relaxed_idle_no", "alert_idle", "idle", "combat_idle",
                                      "stand", "alert_idle_1h", "legs_idle"}) {
    const int row = gc::rtcw_clip_index(table, name);
    if (row >= 0) return size_t(row);
  }
  return 0;
}

}  // namespace

std::string_view rtcw_corpse_marks(std::string_view model) {
  return model == "loper" ? kLoper : kHumanMarks;
}

std::vector<gc::RtcwFigurePose> rtcw_bending_poses(const gc::RtcwFigure& figure) {
  std::vector<gc::RtcwFigurePose> out;
  const auto add = [&](size_t clip, int32_t step) {
    const gc::RtcwClip& c = figure.table.clips[clip];
    gc::RtcwFigurePose& p = out.emplace_back();
    p.timed = true;
    p.legs_frames.from = p.legs_frames.to =
        c.first + std::max(c.frames - 1, 0) * step / (kClipSteps - 1);
    p.torso_frames = p.legs_frames;
  };
  // One made only for its scenes never falls: its clips are of lying on a table or the like.
  const auto dies = [](const gc::RtcwClip& c) {
    return c.name.starts_with("death") || c.name.starts_with("both_death");
  };
  if (!figure.has_table || std::ranges::none_of(figure.table.clips, dies)) return {};
  add(resting(figure.table), 0);
  constexpr std::array<std::string_view, 12> kBends{
      "death", "alert_run", "run",  "walk",       "alert_crch", "attack",
      "throw", "climb_up",  "kick", "both_death", "legs_run",   "torso_attack"};
  constexpr size_t kMost = 72, kOfEach = 4;
  for (const std::string_view bend : kBends) {
    size_t taken = 0;
    for (size_t n = 0; n < figure.table.clips.size() && taken < kOfEach; ++n) {
      if (!figure.table.clips[n].name.starts_with(bend) || figure.table.clips[n].frames < 2)
        continue;
      ++taken;
      for (int32_t step = 0; step < kClipSteps && out.size() < kMost; ++step) add(n, step);
    }
  }
  return out;
}

}  // namespace shooters_edge::client
