// The death camera (games/shooters_edge/client/view/death_view.hpp, v_deathcam): off, the view is
// the classic one; on, a dead player's eye moves onto his fallen body's head and rides it, level at
// 1 and turning with the head at 2; living again, the classic view comes back; the view's angles
// read back from its axes.
//
// ge:summary Tests: v_deathcam's eye on the fallen body's head, level or turning, and its angles
// ge:keywords test v_deathcam death-camera death_view dead_head angles_of_axes head
// ge:skill camera shooter
#include <cmath>

#include "check.hpp"
#include "core/math.hpp"
#include "ragdoll/corpse.hpp"
#include "shooters_edge/client/view/death_view.hpp"
#include "shooters_edge_fallen_support.hpp"

namespace cl = shooters_edge::client;

namespace {

constexpr int kMe = 1;

// His body in empty space, struck on the head so it tumbles.
struct Mine {
  // No ground anywhere near.
  ge::shooter::BoxHull far = ge::shooter::make_box_hull({-10, -10, -40000}, {10, 10, -39990});
  ge::shooter::Hull hull = far.hull();
  cl::FallenWorld world;
  cl::FallenBodies bodies;
  double t = 0;
  Mine() {
    world.hull = &hull;
    world.gravity_m = 0;
    CHECK(ge::test::drop_man(bodies, world, {0, 0, 0}, 0, kMe) == 0);
    bodies.bodies[0].ground = false;
    ge::ragdoll::Blow b;
    b.kind = ge::ragdoll::Blow::round;
    b.at = bodies.bodies[0].corpse.part[2].at.p;
    b.push = {40, 0, 60};
    ge::ragdoll::strike(bodies.bodies[0].corpse, b);
  }
  void run(double seconds) {
    const double eye[3] = {0, 0, 0};
    t += seconds;
    cl::step_fallen(bodies, world, eye, t);
  }
};

ge::render::FrameView classic_view() {
  ge::render::FrameView v;
  v.eye[0] = 0, v.eye[1] = 1.4, v.eye[2] = 0;
  v.heading = 0.3, v.pitch = 0, v.roll = 80 * ge::core::kPi / 180;  // the classic dead roll
  return v;
}

}  // namespace

TEST(angles_read_back_from_axes) {
  const ge::core::Quat q = ge::core::from_euler(0.7, -0.4, 0.25);
  double h = 0, p = 0, roll = 0;
  cl::angles_of_axes(ge::core::rotate(q, {0, 0, 1}), ge::core::rotate(q, {0, 1, 0}), h, p, roll);
  CHECK(std::fabs(h - 0.7) < 1e-9 && std::fabs(p + 0.4) < 1e-9 && std::fabs(roll - 0.25) < 1e-9);
}

TEST(off_or_alive_the_view_is_the_classic_one) {
  Mine mine;
  cl::DeathView d;
  ge::render::FrameView v = classic_view();
  cl::death_view(d, 0, {.entity = kMe, .dead = true, .fallen = &mine.bodies}, 1, v);
  CHECK(v.eye[1] == 1.4 && v.roll == classic_view().roll);
  cl::death_view(d, 2, {.entity = kMe, .dead = false, .fallen = &mine.bodies}, 1, v);
  CHECK(v.eye[1] == 1.4 && !d.active);
}

TEST(on_the_eye_rides_the_head_level_at_1_and_turning_at_2) {
  for (const int mode : {1, 2}) {
    Mine mine;
    cl::DeathView d;
    ge::render::FrameView v = classic_view();
    cl::death_view(d, mode, {.entity = kMe, .dead = true, .fallen = &mine.bodies}, 0, v);
    CHECK_MSG(std::fabs(v.eye[1] - 1.4) < 1e-9, "the first frame starts at the classic eye");
    double t = 0;
    for (int f = 0; f < 60; ++f) {  // a second at 60 frames
      mine.run(1.0 / 60);
      t += 1.0 / 60;
      v = classic_view();
      cl::death_view(d, mode, {.entity = kMe, .dead = true, .fallen = &mine.bodies}, t, v);
    }
    cl::DeadHead head;
    CHECK(cl::dead_head(mine.bodies, kMe, head));
    const double off = std::sqrt((v.eye[0] - head.eye.x) * (v.eye[0] - head.eye.x) +
                                 (v.eye[1] - head.eye.y) * (v.eye[1] - head.eye.y) +
                                 (v.eye[2] - head.eye.z) * (v.eye[2] - head.eye.z));
    CHECK_MSG(off < 1e-9, "after the ease the eye is on the head");
    if (mode == 1) CHECK_MSG(std::fabs(v.roll) < 1e-6, "level: no roll");
    if (mode == 2)
      CHECK_MSG(std::fabs(v.roll - classic_view().roll) > 0.05, "turned with the head");
  }
}
