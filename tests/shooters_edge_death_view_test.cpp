// The death camera (games/shooters_edge/client/death_view.hpp, v_deathcam): off, the view is the
// classic one; on, a dead player's eye moves onto his limp body's head and rides it, level at 1 and
// turning with the head at 2; living again, the classic view comes back; the view's angles read
// back from its axes.
//
// ge:summary Tests: v_deathcam's eye on the limp body's head, level or turning, and its angles
// ge:keywords test v_deathcam death-camera death_view ragdoll_head angles_of_axes head
// ge:skill camera shooter
#include <cmath>
#include <vector>

#include "check.hpp"
#include "core/math.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/shapes.hpp"
#include "shooters_edge/client/death_view.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::ragdoll;
using ge::core::Vec3;

namespace {

constexpr int kMe = 1;

// A biped's mesh standing at `at` (world m, y up) facing +z, 1.6 m tall.
std::vector<Vec3> standing_mesh(const Vec3& at) {
  std::vector<Vec3> m;
  const gr::Shape& s = gr::biped();
  for (int32_t b = 0; b < s.bones; ++b)
    for (int32_t i = 0; i <= 4; ++i) {
      const gr::JointDef& p = s.joint[s.bone[b].a];
      const gr::JointDef& q = s.joint[s.bone[b].b];
      const double t = i / 4.0;
      const Vec3 c{at.x + (p.x + (q.x - p.x) * t) * 0.8, at.y + (p.y + (q.y - p.y) * t) * 1.6,
                   at.z + (p.z + (q.z - p.z) * t) * 0.4};
      for (const Vec3& o : {Vec3{0.05, 0, 0}, Vec3{-0.05, 0, 0}, Vec3{0, 0, 0.05},
                            Vec3{0, 0, -0.05}})
        m.push_back({c.x + o.x, c.y + o.y, c.z + o.z});
    }
  return m;
}

// His limp body, struck on the head so it tumbles, in empty space.
cl::Ragdolls my_body() {
  cl::Ragdolls r;
  cl::Ragdoll b;
  b.shape = &gr::biped();
  b.entity = kMe;
  const std::vector<Vec3> mesh = standing_mesh({0, 0, 0});
  gr::Frame f;
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, f);
  gr::Settings s;
  s.gravity = {0, 0, 0};
  b.body = gr::make_body(gr::biped(), fit, {0, 0, 0}, s);
  gr::strike(b.body, b.body.at[b.body.bone[1].b], {3, 0, 4});
  r.bodies.push_back(b);
  return r;
}

ge::render::FrameView classic_view() {
  ge::render::FrameView v;
  v.eye[0] = 0, v.eye[1] = 1.4, v.eye[2] = 0;
  v.heading = 0.3, v.pitch = 0, v.roll = 80 * ge::core::kPi / 180;  // the classic dead roll
  return v;
}

void run(cl::Ragdolls& r, double seconds) {
  for (int i = 0; i < static_cast<int>(seconds * 120); ++i)
    gr::step_body(r.bodies[0].body, gr::World{});
}

}  // namespace

TEST(angles_read_back_from_axes) {
  const ge::core::Quat q = ge::core::from_euler(0.7, -0.4, 0.25);
  double h = 0, p = 0, roll = 0;
  cl::angles_of_axes(ge::core::rotate(q, {0, 0, 1}), ge::core::rotate(q, {0, 1, 0}), h, p, roll);
  CHECK(std::fabs(h - 0.7) < 1e-9 && std::fabs(p + 0.4) < 1e-9 && std::fabs(roll - 0.25) < 1e-9);
}

TEST(off_or_alive_the_view_is_the_classic_one) {
  cl::Ragdolls r = my_body();
  cl::DeathView d;
  ge::render::FrameView v = classic_view();
  cl::death_view(d, 0, {.entity = kMe, .dead = true, .ragdolls = &r}, 1, v);
  CHECK(v.eye[1] == 1.4 && v.roll == classic_view().roll);
  cl::death_view(d, 2, {.entity = kMe, .dead = false, .ragdolls = &r}, 1, v);
  CHECK(v.eye[1] == 1.4 && !d.active);
}

TEST(on_the_eye_rides_the_head_level_at_1_and_turning_at_2) {
  for (const int mode : {1, 2}) {
    cl::Ragdolls r = my_body();
    cl::DeathView d;
    ge::render::FrameView v = classic_view();
    cl::death_view(d, mode, {.entity = kMe, .dead = true, .ragdolls = &r}, 0, v);
    CHECK_MSG(std::fabs(v.eye[1] - 1.4) < 1e-9, "the first frame starts at the classic eye");
    double t = 0;
    for (int f = 0; f < 60; ++f) {  // a second at 60 frames
      run(r, 1.0 / 60);
      t += 1.0 / 60;
      v = classic_view();
      cl::death_view(d, mode, {.entity = kMe, .dead = true, .ragdolls = &r}, t, v);
    }
    cl::RagdollHead head;
    CHECK(cl::ragdoll_head(r, kMe, head));
    const double off = std::sqrt((v.eye[0] - head.eye.x) * (v.eye[0] - head.eye.x) +
                                 (v.eye[1] - head.eye.y) * (v.eye[1] - head.eye.y) +
                                 (v.eye[2] - head.eye.z) * (v.eye[2] - head.eye.z));
    CHECK_MSG(off < 1e-9, "after the ease the eye is on the head");
    if (mode == 1) CHECK_MSG(std::fabs(v.roll) < 1e-6, "level: no roll");
    if (mode == 2) CHECK_MSG(std::fabs(v.roll - classic_view().roll) > 0.05, "turned with the head");
  }
}
