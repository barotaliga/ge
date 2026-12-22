// The glow round a lamp: when the eye sees it, how it comes and goes, how large it stands.
//
// ge:summary Tests: a lamp's glow in and out of view, its fade, and its size by distance
// ge:keywords rtcw rtcw_glow corona flare fade billboard
// ge:skill render testing

#include <cmath>
#include <cstdint>

#include "check.hpp"
#include "shooters_edge/rtcw/client/rtcw_glow.hpp"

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

TEST(a_body_on_the_way_hides_what_is_behind_it) {
  const cl::RtcwSceneBox body{.least = {100, -18, -24}, .most = {136, 18, 48}};
  const float eye[3] = {0, 0, 0}, behind[3] = {500, 0, 0}, over[3] = {500, 0, 300},
              before[3] = {90, 0, 0}, beside[3] = {0, 500, 0};
  CHECK(cl::rtcw_box_between(body, eye, behind));
  CHECK(cl::rtcw_box_between(body, behind, eye));
  CHECK(!cl::rtcw_box_between(body, eye, over));
  CHECK(!cl::rtcw_box_between(body, eye, before));
  CHECK(!cl::rtcw_box_between(body, eye, beside));
}

TEST(a_glow_fades_in_and_out_over_a_fifth_of_a_second) {
  cl::RtcwGlowFade fade;
  CHECK(cl::step_rtcw_glow(fade, true, 1000) == 1);  // there when first looked for
  CHECK(cl::step_rtcw_glow(fade, false, 1050) == 1);
  CHECK(std::fabs(cl::step_rtcw_glow(fade, false, 1150) - 0.5f) < 1e-6f);
  CHECK(cl::step_rtcw_glow(fade, false, 1300) == 0);
  CHECK(cl::step_rtcw_glow(fade, true, 1400) == 0);
  CHECK(std::fabs(cl::step_rtcw_glow(fade, true, 1500) - 0.5f) < 1e-6f);
  cl::RtcwGlowFade unseen;
  CHECK(cl::step_rtcw_glow(unseen, false, 1000) == 0);
}

TEST(an_item_looked_at_brightens_at_once_and_dims_over_a_second) {
  cl::RtcwGlowFade fade;
  CHECK(cl::step_rtcw_find(fade, false, 1000) == 1);
  CHECK(cl::step_rtcw_find(fade, true, 2000) == 1);
  CHECK(cl::step_rtcw_find(fade, true, 2125) == 2);
  CHECK(cl::step_rtcw_find(fade, true, 3000) == 4);
  CHECK(cl::step_rtcw_find(fade, false, 3100) == 4);
  CHECK(cl::step_rtcw_find(fade, false, 3600) == 2);
  CHECK(cl::step_rtcw_find(fade, false, 5000) == 1);
  CHECK(cl::step_rtcw_find(fade, true, 100) == 1);  // the clock went back
}

TEST(a_glow_faces_the_eye_and_shrinks_with_distance_to_its_least) {
  const cl::RtcwGlowEye eye = eye_ahead();
  float near[4][3], far[4][3];
  CHECK(cl::rtcw_glow_corners(glow_at(64, 0, 0), eye, near));
  CHECK(cl::rtcw_glow_corners(glow_at(1024, 0, 0), eye, far));
  CHECK(!cl::rtcw_glow_corners(glow_at(-64, 0, 0), eye, far));
  const float wide = near[0][1] - near[2][1], less = far[0][1] - far[2][1];
  CHECK(wide > less);
  // At any distance it spans at least an eighth of a screen ten units wide where it is laid.
  CHECK(less > 10.0f / 8 && less < 10.0f / 7);
  for (const auto& corner : near) CHECK(corner[0] == near[0][0]);
}
