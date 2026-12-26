// The jolt (engine/camera/jolt.hpp): a blast shakes less with distance and not at all past its
// reach, dies with its length and never passes the row's most however many go off; the head goes
// with a blow, from every side, and comes back; an ordinary landing does nothing and a hard one
// dips the eyes, a harder one more; a strength of 0 leaves a pose's bits alone; the frame rate
// changes no path; v_jolt registers only when a game asks.
//
// ge:summary Tests: the jolt's blast falloff, blow directions, landing dip, limits, rates, v_jolt
// ge:keywords test camera jolt blast distance blow landing dip v_jolt frame-rate
// ge:skill camera testing
#include <algorithm>
#include <cmath>
#include <string>

#include "camera/cvars.hpp"
#include "camera/jolt.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "core/math.hpp"

namespace cam = ge::camera;
namespace con = ge::console;
using ge::core::Vec3;

namespace {

// The furthest each part of the move went over a run.
struct Most {
  double pitch = 0, roll = 0, down = 0, turn = 0;
};

Most watch(const cam::JoltRow& row, cam::JoltState& st, Vec3 eye, double seconds, int hz = 60) {
  Most m;
  const int frames = static_cast<int>(seconds * hz);
  for (int f = 0; f < frames; ++f) {
    const cam::ShakeOut o = cam::step_jolt(row, st, eye, 0, 1.0 / hz, 1);
    if (std::fabs(o.pitch) > std::fabs(m.pitch)) m.pitch = o.pitch;
    if (std::fabs(o.roll) > std::fabs(m.roll)) m.roll = o.roll;
    m.down = std::max(m.down, -o.up);
    m.turn = std::max(m.turn, std::fabs(o.yaw) + std::fabs(o.pitch) + std::fabs(o.roll));
  }
  return m;
}

Most blast_from(double metres) {
  const cam::JoltRow row;
  cam::JoltState st = cam::make_jolt(3);
  cam::jolt_blast(st, {.at = {0, 0, metres}, .reach_m = 12, .length_s = 0.8});
  return watch(row, st, {0, 0, 0}, 0.8);
}

}  // namespace

TEST(a_blast_shakes_less_the_further_off_it_is) {
  const double beside = blast_from(1).turn, near = blast_from(4).turn, far = blast_from(8).turn;
  CHECK_MSG(beside > 1.3 * near && near > 2 * far && far > 0,
            std::to_string(beside) + ", " + std::to_string(near) + ", " + std::to_string(far));
  CHECK(blast_from(12).turn == 0);
  CHECK(blast_from(40).turn == 0);
}

TEST(a_blast_fades_as_the_player_runs_from_it_and_ends_with_its_length) {
  const cam::JoltRow row;
  cam::JoltState st = cam::make_jolt(3);
  cam::jolt_blast(st, {.at = {0, 0, 0}, .reach_m = 12, .length_s = 2});
  watch(row, st, {0, 0, 1}, 1);
  CHECK(st.blast_count == 1);
  const Most away = watch(row, st, {0, 0, 20}, 0.5);
  CHECK_MSG(away.turn < 0.002, "still felt past the reach: " + std::to_string(away.turn));
  watch(row, st, {0, 0, 1}, 0.6);
  CHECK(st.blast_count == 0);
  CHECK(watch(row, st, {0, 0, 1}, 1).turn < 0.001);
}

TEST(many_blasts_never_pass_the_most) {
  const cam::JoltRow row;
  cam::JoltState st = cam::make_jolt(3);
  for (int i = 0; i < 40; ++i) {
    cam::jolt_blast(st, {.at = {1, 0, 0}, .reach_m = 12, .length_s = 0.8, .size = 3});
  }
  CHECK(st.blast_count == cam::kMaxJoltBlasts);
  const Most m = watch(row, st, {0, 0, 0}, 1);
  CHECK(std::fabs(m.pitch) <= row.rumble.pitch + row.tip_pitch);
  CHECK(std::fabs(m.roll) <= row.rumble.roll + row.tip_roll);
}

TEST(the_head_goes_with_the_blow_and_comes_back) {
  const cam::JoltRow row;
  struct Side {
    Vec3 dir;
    double pitch, roll;  // the signs owed
  };
  // Looking along +z: from the front (travelling -z) the view pitches up; from the right
  // (travelling -x) the left side goes down.
  const Side sides[] = {
      {{0, 0, -1}, 1, 0}, {{0, 0, 1}, -1, 0}, {{-1, 0, 0}, 0, -1}, {{3, 0, 0}, 0, 1}};
  for (const Side& s : sides) {
    cam::JoltState st = cam::make_jolt(1);
    cam::jolt_blow(row, st, s.dir, 40, 0);
    const Most m = watch(row, st, {}, 0.3);
    CHECK_MSG(m.pitch * s.pitch > 0.02 || s.pitch == 0, "pitch " + std::to_string(m.pitch));
    CHECK_MSG(m.roll * s.roll > 0.04 || s.roll == 0, "roll " + std::to_string(m.roll));
    if (s.pitch == 0) CHECK(std::fabs(m.pitch) < 1e-9);
    if (s.roll == 0) CHECK(std::fabs(m.roll) < 1e-9);
    watch(row, st, {}, 0.5);
    CHECK(watch(row, st, {}, 0.2).turn < 0.002);
  }
  // The look's own axes: facing +x, a blow travelling -x comes from the front.
  cam::JoltState st = cam::make_jolt(1);
  cam::jolt_blow(row, st, {-1, 0, 0}, 40, ge::core::kPi / 2);
  CHECK(watch(row, st, {}, 0.3).pitch > 0.02);
  // Harder blows tip further, never past the most; one with no direction does nothing.
  double last = 0;
  for (const double size : {5.0, 20.0, 60.0, 200.0, 2000.0}) {
    cam::JoltState hit = cam::make_jolt(1);
    cam::jolt_blow(row, hit, {1, 0, 0}, size, 0);
    const double roll = watch(row, hit, {}, 0.3).roll;
    CHECK(roll >= last && roll <= row.tip_roll);
    last = roll;
  }
  cam::JoltState none = cam::make_jolt(1);
  cam::jolt_blow(row, none, {0, 0, 0}, 50, 0);
  CHECK(watch(row, none, {}, 0.3).turn == 0);
}

TEST(a_hard_landing_dips_and_an_ordinary_one_does_not) {
  const cam::JoltRow row;
  double last = 0;
  for (const double fall : {3.0, 7.0, 10.0, 14.0, 20.0, 60.0}) {
    cam::JoltState st = cam::make_jolt(1);
    cam::jolt_landing(row, st, fall);
    const Most m = watch(row, st, {}, 0.6);
    if (fall < row.land_from_mps) {
      CHECK(m.down == 0 && m.turn == 0);
    } else {
      CHECK_MSG(m.down > last && m.down <= row.dip_m, "dip " + std::to_string(m.down));
      CHECK(m.pitch < 0);
    }
    last = m.down;
  }
}

TEST(nothing_happened_or_a_strength_of_0_leaves_the_pose_alone) {
  const cam::JoltRow row;
  cam::Pose p;
  p.eye = {1.25, 2.5, -3.75};
  p.yaw = 0.7;
  p.pitch = -0.2;
  p.roll = 0.05;
  cam::Pose q = p;
  cam::JoltState st = cam::make_jolt(9);
  cam::place_shake(cam::step_jolt(row, st, p.eye, p.yaw, 1.0 / 60, 1), q);
  cam::jolt_blast(st, {.at = {1, 2, -3}});
  cam::jolt_blow(row, st, {1, 0, 0}, 50, 0);
  cam::jolt_landing(row, st, 20);
  for (int f = 0; f < 10; ++f) {
    cam::place_shake(cam::step_jolt(row, st, p.eye, p.yaw, 1.0 / 60, 0), q);
  }
  CHECK_BITS(q.eye.x, p.eye.x);
  CHECK_BITS(q.eye.y, p.eye.y);
  CHECK_BITS(q.eye.z, p.eye.z);
  CHECK_BITS(q.yaw, p.yaw);
  CHECK_BITS(q.pitch, p.pitch);
  CHECK_BITS(q.roll, p.roll);
  // Settled (a respawn), it is still at once.
  cam::settle_jolt(st);
  CHECK(cam::step_jolt(row, st, p.eye, p.yaw, 1.0 / 60, 1).up == 0);
  CHECK(watch(row, st, p.eye, 0.5).turn == 0);
}

TEST(every_frame_rate_draws_one_path) {
  const cam::JoltRow row;
  const auto run = [&](int hz) {
    cam::JoltState st = cam::make_jolt(5);
    cam::jolt_blast(st, {.at = {0, 0, 3}, .reach_m = 12, .length_s = 0.8});
    cam::jolt_blow(row, st, {1, 0, -1}, 40, 0);
    cam::jolt_landing(row, st, 14);
    cam::ShakeOut o;
    for (int f = 0; f < hz / 5; ++f) o = cam::step_jolt(row, st, {}, 0, 1.0 / hz, 1);
    return o;
  };
  const cam::ShakeOut a = run(30), b = run(240);
  CHECK_MSG(std::fabs(a.pitch - b.pitch) < 1e-6 && std::fabs(a.roll - b.roll) < 1e-6 &&
                std::fabs(a.up - b.up) < 1e-6,
            std::to_string(a.pitch - b.pitch) + ", " + std::to_string(a.roll - b.roll));
}

TEST(v_jolt_registers_only_when_asked) {
  con::Console none;
  cam::CameraCvars w;
  cam::add_camera_cvars(none.cvars(), w, {});
  CHECK(none.cvars().find("v_jolt") == nullptr && w.jolt == 0);
  con::Console console;
  cam::CameraCvars v;
  cam::CameraDefaults d;
  d.jolt_rows = true;
  d.jolt = 1;
  cam::add_camera_cvars(console.cvars(), v, d);
  CHECK(v.jolt == 1);
  console.execute("v_jolt 0.5");
  CHECK(v.jolt == 0.5);
}
