// kits/brush/app/water_figures.hpp: a place seen by the figures' block falls where the pool's own
// planar mirror has it, left for right, at the same depth; and what is under the level is cut off.
//
// ge:summary Test: the models' picture and a pool's planar mirror agree on where a thing is
// ge:keywords test water-figures planar-mirror turn_to_water mirror_matrices left-for-right
// ge:skill brush testing
#include "brush/app/water_figures.hpp"

#include <algorithm>
#include <cmath>

#include "check.hpp"
#include "render/view.hpp"

namespace {
namespace ba = ge::brush::app;
namespace gr = ge::render;

void seen(const float m[16], const double p[3], double out[3]) {
  double c[4];
  for (int r = 0; r < 4; ++r)
    c[r] = double(m[r]) * p[0] + double(m[4 + r]) * p[1] + double(m[8 + r]) * p[2] +
           double(m[12 + r]);
  for (int k = 0; k < 3; ++k) out[k] = c[k] / c[3];
}

TEST(a_lamp_stands_where_the_mirror_has_its_wall) {
  gr::FrameView view;
  view.eye[0] = 3, view.eye[1] = 4.5, view.eye[2] = -2;
  view.heading = 0.4, view.pitch = -0.3;
  constexpr double kLevel = 1.25;
  const gr::CameraMatrices cam = gr::camera_matrices(view, 1.6);
  gr::FrameUniforms block{};
  std::copy_n(cam.view_proj.m, 16, block.view_proj);
  std::copy_n(cam.inv_view_proj.m, 16, block.inv_view_proj);
  float mirror[16], back[16];
  ba::mirror_matrices(block.view_proj, block.inv_view_proj, mirror, back);
  gr::GlassMirror m;
  ba::turn_to_water(block, view, kLevel, m);
  CHECK(std::fabs(m.eye[1] - (2 * kLevel - view.eye[1])) < 1e-9);
  const double at[2][3] = {{7, 3, 6}, {5, 1.5, 9}};
  for (const auto& p : at) {
    double from_eye[3], from_image[3];
    for (int k = 0; k < 3; ++k) from_eye[k] = p[k] - view.eye[k], from_image[k] = p[k] - m.eye[k];
    double a[3], b[3];
    seen(block.view_proj, from_eye, a);
    seen(mirror, from_image, b);
    CHECK_MSG(std::fabs(a[0] + b[0]) < 1e-4 && std::fabs(a[1] - b[1]) < 1e-4 &&
                  std::fabs(a[2] - b[2]) < 1e-5,
              "the lamp is not where the mirror has it");
  }
  // The block's sixth plane: over the level or under it, from the eye.
  const auto over = [&](double y) {
    return double(block.planes[5][1]) * (y - view.eye[1]) + double(block.planes[5][3]);
  };
  CHECK(over(kLevel + 0.1) > 0 && over(kLevel - 0.1) < 0);
  CHECK(block.eye_delta[3] == 1);
}

}  // namespace
