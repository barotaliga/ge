// Return to Castle Wolfenstein's tables for the modern look: the pictures that are windows, and
// where its characters bend when they fall.
//
// ge:summary Tests: which pictures of this game's maps are glass, and its characters' bones
// ge:keywords rtcw return-to-castle-wolfenstein rtcw-windows window-row ragdoll corpse-marks loper
// ge:keywords rtcw_bending_poses test
// ge:skill brush assets testing

#include <algorithm>
#include <string>
#include <vector>

#include "brush/windows.hpp"
#include "check.hpp"
#include "ragdoll/marks.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/rtcw/client/rtcw_corpse_marks.hpp"
#include "shooters_edge/rtcw/client/rtcw_windows.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_load.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
using ge::brush::Window;

gc::RtcwFigure figure_with(const std::vector<std::string>& clips) {
  gc::RtcwFigure f;
  f.has_table = true;
  int32_t first = 0;
  for (const std::string& name : clips) {
    gc::RtcwClip c;
    c.name = name;
    c.first = first;
    c.frames = 10;
    first += c.frames;
    f.table.clips.push_back(c);
  }
  return f;
}

}  // namespace

TEST(panes_are_seen_through_and_leaded_windows_on_walls_are_painted_ones) {
  const auto rows = cl::rtcw_window_rows();
  CHECK(ge::brush::window_of(rows, "textures/sfx/glass", true) == Window::clear);
  CHECK(ge::brush::window_of(rows, "textures/chateau/window_c03a_750", false) == Window::painted);
  CHECK(ge::brush::window_of(rows, "textures/chateau/wall_c03", false) == Window::none);
}

TEST(half_a_man_bends_at_his_own_marks_and_every_other_like_a_person) {
  CHECK(cl::rtcw_corpse_marks("infantryss") == cl::kHumanMarks);
  const std::string_view loper = cl::rtcw_corpse_marks("loper");
  CHECK(loper != cl::kHumanMarks);
  const ge::ragdoll::MarksRead read = ge::ragdoll::read_marks(loper);
  CHECK_MSG(read.error.empty(), read.error);
}

TEST(bones_are_found_from_rest_first_and_none_for_one_who_never_dies) {
  const std::vector<gc::RtcwFigurePose> poses =
      cl::rtcw_bending_poses(figure_with({"death_head1", "relaxed_idle_no", "run_fwd"}));
  CHECK(poses.size() == 9);  // at rest, and four moments of a death and of a run
  if (!poses.empty()) CHECK(poses.front().legs_frames.from == 10);
  CHECK(cl::rtcw_bending_poses(figure_with({"relaxed_idle_no", "run_fwd"})).empty());
  CHECK(cl::rtcw_bending_poses({}).empty());
}
