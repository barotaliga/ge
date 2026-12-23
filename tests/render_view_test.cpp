// engine/render/view.hpp: the camera's matrices put what is ahead in the middle of the frame,
// what is to the right on the right and what is above at the top; depth is reversed (1 at the
// near plane, falling toward 0 with distance); the inverse undoes the product; the frustum's
// planes keep what is in view and refuse what is behind or beside; a depth read back unprojects
// to how far the point it came from is.
//
// ge:summary Tests for the camera: projection sides, reversed depth, inverse, frustum planes
// ge:keywords test render camera view projection reverse-z frustum inverse heading
// ge:keywords depth_distance
// ge:skill render testing
#include <cmath>
#include <limits>

#include "check.hpp"
#include "render/view.hpp"

namespace {

namespace gr = ge::render;
using ge::render::aim_at;
using ge::render::camera_matrices;
using ge::render::FrameView;
using ge::render::SkyBody;

// Clip coordinates of a camera-relative point, divided through.
void project(const ge::render::Mat4& m, double x, double y, double z, double ndc[3]) {
  const float in[4] = {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), 1};
  float out[4];
  ge::render::transform(m, in, out);
  for (int i = 0; i < 3; ++i) ndc[i] = out[i] / out[3];
}

bool inside(const ge::render::CameraMatrices& c, double x, double y, double z) {
  for (const auto& p : c.planes) {
    if (p[0] * x + p[1] * y + p[2] * z + p[3] < 0) return false;
  }
  return true;
}

}  // namespace

TEST(heading_zero_looks_along_plus_z_with_plus_x_on_the_right) {
  FrameView v;
  v.heading = 0;
  v.pitch = 0;
  const auto c = camera_matrices(v, 16.0 / 9.0);
  double n[3];
  project(c.view_proj, 0, 0, 10, n);
  CHECK(std::fabs(n[0]) < 1e-6 && std::fabs(n[1]) < 1e-6);
  project(c.view_proj, 1, 0, 10, n);
  CHECK(n[0] > 0.01);
  project(c.view_proj, 0, 1, 10, n);
  CHECK(n[1] > 0.01);
}

TEST(heading_turns_clockwise_from_above_toward_plus_x) {
  FrameView v;
  v.heading = 3.14159265358979 / 2;  // looking along +x
  const auto c = camera_matrices(v, 1.0);
  double n[3];
  project(c.view_proj, 10, 0, 0, n);
  CHECK(std::fabs(n[0]) < 1e-6);
  project(c.view_proj, 10, 0, -1, n);  // -z is to the right when facing +x
  CHECK(n[0] > 0.01);
}

TEST(depth_is_reversed_and_infinite) {
  FrameView v;
  v.near_m = 0.1;
  const auto c = camera_matrices(v, 1.0);
  double near_p[3], mid[3], far_p[3];
  project(c.view_proj, 0, 0, 0.1, near_p);
  project(c.view_proj, 0, 0, 10, mid);
  project(c.view_proj, 0, 0, 1e6, far_p);
  CHECK(std::fabs(near_p[2] - 1.0) < 1e-5);
  CHECK(mid[2] < near_p[2] && far_p[2] < mid[2] && far_p[2] > 0);
}

TEST(inverse_undoes_the_product) {
  FrameView v;
  v.heading = 0.7;
  v.pitch = -0.3;
  v.fov_y = 0.9;
  const auto c = camera_matrices(v, 1.5);
  const auto id = ge::render::mul(c.inv_view_proj, c.view_proj);
  for (int col = 0; col < 4; ++col) {
    for (int row = 0; row < 4; ++row) {
      const float want = col == row ? 1.0f : 0.0f;
      CHECK(std::fabs(id.m[col * 4 + row] - want) < 1e-4f);
    }
  }
}

TEST(frustum_planes_keep_what_is_in_view) {
  FrameView v;
  v.heading = 0;
  v.fov_y = 1.0;
  const auto c = camera_matrices(v, 1.0);
  CHECK(inside(c, 0, 0, 50));
  CHECK(!inside(c, 0, 0, -50));   // behind
  CHECK(!inside(c, 200, 0, 50));  // far to the right
  CHECK(!inside(c, 0, 0, 0.05));  // before the near plane
  CHECK(inside(c, 0, 0, 1e5));    // no far plane
}

TEST(a_depth_unprojects_to_its_distance) {
  FrameView v;
  v.heading = 0.4;
  v.pitch = -0.2;
  const auto c = camera_matrices(v, 16.0 / 9.0);
  // Points ahead and off to the side, near and far: each one's depth gives back its distance.
  const double points[][3] = {{0.5, -1.0, 6.0}, {-30.0, -12.0, 200.0}, {400.0, 80.0, 2500.0}};
  for (const auto& p : points) {
    const float in[4] = {static_cast<float>(p[0]), static_cast<float>(p[1]),
                         static_cast<float>(p[2]), 1};
    float out[4];
    ge::render::transform(c.view_proj, in, out);
    const double d =
        ge::render::depth_distance(c, out[0] / out[3], out[1] / out[3], out[2] / out[3]);
    const double want = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
    CHECK(std::fabs(d - want) < want * 1e-4);
  }
  CHECK(ge::render::depth_distance(c, 0, 0, 0.0f) == std::numeric_limits<double>::infinity());
}

TEST(aim_at_looks_at_the_real_sun_or_the_moon) {
  FrameView v;
  v.sun_azimuth = 1.0;
  v.sun_elevation = 0.2;
  v.night.moon_azimuth = -2.0;
  v.night.moon_elevation = 0.5;
  v.fov_y = 0.7;
  aim_at(v, SkyBody::sun);
  CHECK(v.heading == 1.0 && v.pitch == 0.2 && v.fov_y == 0.7);
  aim_at(v, SkyBody::moon);
  CHECK(v.heading == -2.0 && v.pitch == 0.5);
  // When the moon is the key, the view's own sun is the moon's: the real sun is the night's.
  v.night.moon_key = true;
  v.night.sun_azimuth = 3.0;
  v.night.sun_elevation = -0.1;
  aim_at(v, SkyBody::sun);
  CHECK(v.heading == 3.0 && v.pitch == -0.1);
}

TEST(gas_rows_carry_the_moments_lights) {
  gr::GasLights gas;
  gas.count = 99;  // never past the rows
  gas.light[0].at[1] = 2;
  gas.light[0].colour[0] = 4;
  gas.light[0].core_m = 0.5;
  gas.light[0].reach_m = 10;
  float rows[2 * gr::kGasLights][4];
  CHECK(gr::gas_rows(gas, rows) == gr::kGasLights);
  CHECK(rows[0][1] == 2.0f && rows[0][3] == 0.25f && rows[1][0] == 4.0f);
  CHECK(std::fabs(rows[1][3] - 0.01f) < 1e-7f);
  CHECK(rows[3][3] == 0.0f);  // no reach: it never fades
  // Its light: colour / (d^2 + core^2) close by, nothing at the reach or past it.
  CHECK(std::fabs(gr::gas_light_at(gas.light[0], 0) - 16) < 1e-9);
  CHECK(gr::gas_light_at(gas.light[0], 1) > gr::gas_light_at(gas.light[0], 2));
  CHECK(gr::gas_light_at(gas.light[0], 10) == 0 && gr::gas_light_at(gas.light[0], 12) == 0);
}

TEST(a_box_is_in_view_when_any_of_it_may_be_on_the_screen) {
  FrameView v;
  v.eye[0] = 100;
  v.eye[1] = 5;
  v.eye[2] = -40;
  v.fov_y = 1.0;
  const double lo[3] = {110, 0, -34}, hi[3] = {120, 2, -20};
  int in = 0, out = 0;
  for (int k = 0; k < 72; ++k) {
    v.heading = k * 3.14159265358979 / 36;
    v.pitch = 0.3 * std::sin(k * 1.7);
    v.roll = k % 3 == 0 ? 0.4 : 0;
    const ge::render::CameraMatrices c = camera_matrices(v, 1.6);
    const bool seen = ge::render::box_in_view(c, v.eye, lo, hi);
    (seen ? in : out) += 1;
    // Never said to be out while a point of it projects onto the screen.
    for (int i = 0; i < 5 * 5 * 5 && !seen; ++i) {
      const int row = i / 5 % 5, plane = i / 25;
      const double t[3] = {(i % 5) / 4.0, row / 4.0, plane / 4.0};
      float p[4] = {0, 0, 0, 1}, q[4];
      for (int a = 0; a < 3; ++a)
        p[a] = static_cast<float>(lo[a] + (hi[a] - lo[a]) * t[a] - v.eye[a]);
      ge::render::transform(c.view_proj, p, q);
      CHECK(!(q[3] > 0 && std::fabs(q[0]) < q[3] && std::fabs(q[1]) < q[3]));
    }
  }
  CHECK(in > 8 && out > 36);  // it fills a part of the round, and is behind the eye for most
  // The eye inside it sees it whichever way it looks.
  const double round_lo[3] = {90, 0, -50}, round_hi[3] = {110, 10, -30};
  CHECK(ge::render::box_in_view(camera_matrices(v, 1.6), v.eye, round_lo, round_hi));
}
