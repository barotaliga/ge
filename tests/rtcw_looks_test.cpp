// Return to Castle Wolfenstein's tables for the modern look: the pictures that are windows,
// the skies its maps stand under, and where its characters bend when they fall.
//
// ge:summary Tests: this game's glass, the skies of its maps and its characters' bones
// ge:keywords rtcw return-to-castle-wolfenstein rtcw-windows window-row ragdoll corpse-marks loper
// ge:keywords rtcw_bending_poses rtcw-skies sky-row test
// ge:skill bsp assets testing

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/windows.hpp"
#include "check.hpp"
#include "ragdoll/marks.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_corpse_marks.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_getting_up.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_skies.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_windows.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
using ge::bsp::Window;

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

bool near(float a, float b, float within) { return std::abs(a - b) <= within; }

gc::RtcwMesh mesh(std::string_view part, const std::vector<float>& positions) {
  gc::RtcwMesh m;
  m.part = part;
  m.positions = positions;
  return m;
}

}  // namespace

TEST(panes_are_seen_through_and_leaded_windows_on_walls_are_painted_ones) {
  const auto rows = cl::rtcw_window_rows();
  CHECK(ge::bsp::window_of(rows, "textures/sfx/glass", true) == Window::clear);
  CHECK(ge::bsp::window_of(rows, "textures/chateau/window_c03a_750", false) == Window::painted);
  CHECK(ge::bsp::window_of(rows, "textures/chateau/wall_c03", false) == Window::none);
}

// A sky with no row of its own is dealt one by its colours, and a grey night comes out blood red.
TEST(every_sky_of_the_games_own_maps_has_a_row) {
  constexpr std::string_view kSkies[] = {"km_beachsky",
                                         "mx_assaultsky",
                                         "nerve_castlesky",
                                         "sky_baseout",
                                         "sky_baseout2",
                                         "sky_baseout_night",
                                         "sky_boss1_b25",
                                         "sky_boss1_night",
                                         "sky_boss1_skybox",
                                         "sky_boss2_2",
                                         "sky_castle_night",
                                         "sky_castle_night_skybox",
                                         "sky_chateau_night2",
                                         "sky_dam_night",
                                         "sky_dam_night_skybox",
                                         "sky_dark",
                                         "sky_dig",
                                         "sky_end_night",
                                         "sky_escape1",
                                         "sky_escape2",
                                         "sky_fac",
                                         "sky_forest",
                                         "sky_newcrypt",
                                         "sky_norway",
                                         "sky_osa",
                                         "sky_swf",
                                         "sky_trainyard",
                                         "sky_tram",
                                         "sky_village2_night",
                                         "sky_wreck",
                                         "sky_xlabs",
                                         "town_sky",
                                         "town_skydak"};
  for (const std::string_view sky : kSkies)
    CHECK_MSG(!ge::bsp::row_for(cl::rtcw_sky_rows(), "", std::format("skies/{}", sky)).mood.empty(),
              std::string(sky));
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

// A body lying turned about and elsewhere: the figure starts as it lay, ends in its clip, and is
// as large halfway as at either end.
TEST(who_gets_up_comes_out_of_the_body_that_lay_there) {
  const std::vector<float> clip{0, 0, 0, 60, 0, 0, 60, 10, 0, 30, 0, 8};
  const float origin[3] = {100, 200, 24};
  cl::RtcwLayPart hat{.positions = {1, 2, 3}, .hat = true}, skin;
  for (size_t n = 0; n < clip.size(); n += 3)  // half a turn about the upright
    for (const float x : {130 - clip[n], 190 - clip[n + 1], 4 + clip[n + 2]})
      skin.positions.push_back(x);
  cl::RtcwRise rise{.lay = {hat, skin}, .from_s = 5};
  CHECK(cl::rtcw_rise_left(rise, 5) == 1);
  CHECK(cl::rtcw_rise_left(rise, 5 + cl::kRtcwRiseS) == 0);

  const auto eased = [&](double left) {
    gc::RtcwPosedFigure posed;
    posed.meshes = {mesh("body", clip), mesh("weapon", {60, 0, 0})};
    CHECK(cl::ease_rise(rise, origin, true, left, posed));
    CHECK(near(posed.meshes[1].positions[0], posed.meshes[0].positions[3], 1e-3f));  // in his hand
    return posed.meshes[0].positions;
  };
  const std::vector<float> first = eased(1), half = eased(0.5), last = eased(0);
  for (size_t n = 0; n < clip.size(); ++n) {
    CHECK(near(first[n], skin.positions[n] - origin[n % 3], 1e-2f));
    CHECK(near(last[n], clip[n], 1e-3f));
  }
  float far = 0;
  for (size_t i = 0; i < 3; ++i) far += (half[3 + i] - half[i]) * (half[3 + i] - half[i]);
  CHECK(near(far, 3600, 1));

  gc::RtcwPosedFigure other;
  other.meshes = {mesh("body", {0, 0, 0})};
  CHECK(!cl::ease_rise(rise, origin, true, 1, other));
}
