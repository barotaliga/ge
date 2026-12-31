// What the eye makes of lamps and items: which lamps it looks towards, the quad a glow is laid as,
// how an item brightens. The glows' size, sight and fade: rtcw_glows_test.cpp.
//
// ge:summary Tests: a lamp in and out of the eye's cone, a glow's quad, an item looked at
// ge:keywords rtcw rtcw_glow corona flare billboard looked-at item
// ge:skill render testing

#include <cmath>
#include <cstdint>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"

namespace cl = shooters_edge::client;

namespace {

cl::RtcwGlowEye eye_ahead() {
  cl::RtcwGlowEye eye;
  eye.axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  return eye;
}

cl::RtcwSceneGlow glow_at(float x, float y, float z) {
  cl::RtcwSceneGlow g;
  g.origin[0] = x, g.origin[1] = y, g.origin[2] = z;
  return g;
}

}  // namespace

TEST(a_glow_is_in_view_ahead_and_near_enough) {
  const cl::RtcwGlowEye eye = eye_ahead();
  CHECK(cl::rtcw_glow_in_view(glow_at(500, 100, 0), eye));
  CHECK(!cl::rtcw_glow_in_view(glow_at(-500, 0, 0), eye));
  CHECK(!cl::rtcw_glow_in_view(glow_at(100, 500, 0), eye));
  CHECK(!cl::rtcw_glow_in_view(glow_at(2000, 0, 0), eye));
  CHECK(cl::rtcw_glow_in_view(glow_at(2000, 0, 0), eye, 2500));
}

TEST(an_item_looked_at_brightens_at_once_and_dims_over_a_second) {
  cl::RtcwFindFade fade;
  CHECK(cl::step_rtcw_find(fade, false, 1000) == 1);
  CHECK(cl::step_rtcw_find(fade, true, 2000) == 1);
  CHECK(cl::step_rtcw_find(fade, true, 2125) == 2);
  CHECK(cl::step_rtcw_find(fade, true, 3000) == 4);
  CHECK(cl::step_rtcw_find(fade, false, 3100) == 4);
  CHECK(cl::step_rtcw_find(fade, false, 3600) == 2);
  CHECK(cl::step_rtcw_find(fade, false, 5000) == 1);
  CHECK(cl::step_rtcw_find(fade, true, 100) == 1);  // the clock went back
}

TEST(a_glow_faces_the_eye_and_spans_its_share_of_the_picture) {
  const cl::RtcwGlowEye eye = eye_ahead();
  const float at[3] = {64, 8, 0};
  float corners[4][3];
  cl::rtcw_glow_corners(at, 0.25f, eye, corners);
  // The picture is twice as wide as what is laid before the eye is far.
  CHECK(std::fabs(corners[0][1] - corners[2][1] - 0.25f * 2 * corners[0][0]) < 1e-5f);
  CHECK(std::fabs(corners[0][2] - corners[1][2] - 0.25f * 2 * corners[0][0]) < 1e-5f);
  const float middle = (corners[0][1] + corners[2][1]) / 2;
  CHECK(std::fabs(middle / corners[0][0] - at[1] / at[0]) < 1e-5f);
  for (const auto& corner : corners) CHECK(corner[0] == corners[0][0]);
}
