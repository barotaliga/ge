// engine/render/glass.hpp's pure half: a body stands in the pane's mirror picture when it is before
// the pane or reaches into it, never when it is behind, and never while no mirror is drawn. The GPU
// half is held by the gpu-glass lab's digest. The triangles a pane can mirror, and the kept rooms
// when the clock goes back.
//
// ge:summary Tests for the window glass's mirror: who stands before the pane and who does not
// ge:keywords test glass window mirror in_glass_mirror figures pane
// ge:skill render testing
#include "render/glass.hpp"

#include <cmath>
#include <vector>

#include "check.hpp"

namespace {

namespace gr = ge::render;

gr::GlassMirror facing_z() {  // a pane in the plane z = 2, seen from beyond it
  gr::GlassMirror m;
  m.on = true;
  m.normal[2] = 1;
  m.from = 2;
  return m;
}

// Where a point (world m) falls in a block's picture: across and up, -1..1.
void falls(const gr::FrameUniforms& u, const double eye[3], const double at[3], double out[2]) {
  double clip[4];
  for (int r = 0; r < 4; ++r) {
    clip[r] = static_cast<double>(u.view_proj[12 + r]);
    for (int c = 0; c < 3; ++c)
      clip[r] += static_cast<double>(u.view_proj[c * 4 + r]) * (at[c] - eye[c]);
  }
  for (int k = 0; k < 2; ++k) out[k] = clip[k] / clip[3];
}

}  // namespace

TEST(before_the_pane) {
  const gr::GlassMirror m = facing_z();
  const double before[3] = {5, 1, 3}, behind[3] = {5, 1, 1};
  CHECK(gr::in_glass_mirror(m, before, 0.5));
  CHECK(!gr::in_glass_mirror(m, behind, 0.5));
  CHECK(gr::in_glass_mirror(m, behind, 1.5));  // its arm reaches through
}

TEST(no_mirror_no_one) {
  gr::GlassMirror m = facing_z();
  m.on = false;
  const double before[3] = {0, 0, 9};
  CHECK(!gr::in_glass_mirror(m, before, 0.5));
}

// The shaders' own text of this is held by the gpu-portal-water lab's lamp.
TEST(an_aimed_lamp_lights_its_cone_and_never_burns_what_is_close) {
  gr::GlassLamp bulb;
  bulb.at[0] = bulb.at[1] = bulb.at[2] = 0;
  const double near[3] = {0, 0, 0.3}, far[3] = {0, 0, 3}, behind[3] = {0, 0, -1};
  CHECK(std::fabs(gr::glass_lamp_lights(bulb, near, 0.03) - 1 / 0.09) <
        1e-9);  // a bare bulb as ever
  CHECK(std::fabs(gr::glass_lamp_lights(bulb, behind, 0.03) - 1) < 1e-9);
  gr::GlassLamp torch = bulb;
  torch.core = 3.5f;
  torch.cone_cos[0] = 0.95f, torch.cone_cos[1] = 0.85f;
  torch.reach = 20;
  const double a = gr::glass_lamp_lights(torch, near, 0.03),
               b = gr::glass_lamp_lights(torch, far, 0.03);
  CHECK(b > 0 && a > b && a < 2 * b);
  const double beside[3] = {2, 0, 2}, past[3] = {0, 0, 20.5};
  CHECK(gr::glass_lamp_lights(torch, beside, 0.03) == 0);
  CHECK(gr::glass_lamp_lights(torch, behind, 0.03) == 0);
  CHECK(gr::glass_lamp_lights(torch, past, 0.03) == 0);
}

// A figure's image falls where the straight line from the eye to its image behind the pane does,
// the picture's left and right swapped.
TEST(the_image_stands_as_far_behind) {
  gr::FrameView v;
  v.eye[0] = 1, v.eye[1] = 1.7, v.eye[2] = 6;
  v.heading = 3.3;  // toward the pane
  gr::FrameUniforms seen{}, mirrored{};
  gr::fill_uniforms(seen, v, 640, 360);
  mirrored = seen;
  gr::GlassMirror m = facing_z();
  gr::turn_to_mirror(mirrored, v, m);
  CHECK(std::fabs(m.eye[2] + 2) < 1e-9);  // 4 m behind the pane as the eye is before it
  const double figure[3] = {0.4, 1.2, 4.5}, image[3] = {0.4, 1.2, -0.5};
  double a[2], b[2];
  falls(mirrored, v.eye, figure, a);  // from the frame's own eye, as it was staged
  falls(seen, v.eye, image, b);
  CHECK(std::fabs(a[0] + b[0]) < 1e-5);
  CHECK(std::fabs(a[1] - b[1]) < 1e-5);
}

// The block says what it is, and which side of the pane is before it.
TEST(the_block_carries_the_pane) {
  gr::FrameView v;
  v.eye[2] = 6;
  gr::FrameUniforms u{};
  gr::fill_uniforms(u, v, 640, 360);
  CHECK(u.eye_delta[3] == 0);
  gr::GlassMirror m = facing_z();
  gr::turn_to_mirror(u, v, m);
  CHECK(u.eye_delta[3] == 1);
  const auto before = [&](double z) {  // a place z m along, from the eye
    return static_cast<double>(u.planes[5][2]) * (z - v.eye[2]) +
           static_cast<double>(u.planes[5][3]);
  };
  CHECK(std::fabs(before(2)) < 1e-6);
  CHECK(before(3) > 0);
  CHECK(before(1) < 0);
}

// A pane mirrors what lies before it: whole triangles first, those through the pane after, and
// nothing behind it or in its own plane.
TEST(only_what_is_before_the_pane_is_turned) {
  const float corners[] = {0, 0, 1, 1, 0, 1, 0, 1, 1,      // behind
                           0, 0, 1, 1, 0, 3, 0, 1, 3,      // through
                           0, 0, 2, 1, 0, 2, 0, 1, 2,      // in it
                           0, 0, 3, 1, 0, 3, 0, 1, 2.5f};  // before
  const gr::GlassMirror m = facing_z();
  uint32_t whole = 0;
  const std::vector<uint32_t> list = gr::triangles_before(corners, m.normal, m.from, whole);
  CHECK(whole == 3);
  CHECK((list == std::vector<uint32_t>{9, 10, 11, 3, 4, 5}));
}

// A clock that goes back lets go of the rooms, and one that is whole does not fade in again.
TEST(a_clock_wound_back_leaves_no_room_held) {
  gr::Glass g;
  g.kept.resize(2);
  g.kept[0] = {.stand = 3, .drawn = 6, .ready = true, .since = 9.9, .age = 10};
  gr::follow_glass_clock(g, 10);
  CHECK(g.kept[0].age == 10);
  CHECK(g.kept[0].since == 9.9);
  gr::follow_glass_clock(g, 2);
  CHECK(g.kept[0].age < 2);
  CHECK(g.kept[0].since <= 2 - g.settings.fade_s);
  CHECK(std::isinf(g.kept[1].age));  // never given out: still the first to go
  gr::follow_glass_clock(g, 3);
  CHECK(g.kept[0].age < 2);
}
