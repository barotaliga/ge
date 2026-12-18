// engine/ragdoll's joint limits: a turn splits into its swing and its twist; every joint of a
// biped starts inside its bounds; a head wrenched round 170 degrees is put back inside 90; a knee
// forced forward and an elbow forced back are put back to their stops; through a fall under hard
// blows no joint of a biped leaves its bounds; a derived hinge forced the wrong way is put back to
// its stop.
//
// ge:summary Test: ragdoll joint limits: swing-twist split, neck turn, one-way knees and elbows
// ge:keywords test ragdoll joint limit swing twist neck knee elbow hinge derived anatomy
// ge:skill assets testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "core/quat.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/derive.hpp"
#include "ragdoll/limits.hpp"
#include "ragdoll/samples.hpp"
#include "ragdoll/shapes.hpp"

namespace {

namespace gr = ge::ragdoll;
namespace gc = ge::core;
using gr::Vec3;

constexpr double kPi = 3.14159265358979323846;

// A creature's mesh standing at the origin facing +z: rings of points round every bone of `shape`.
std::vector<Vec3> mesh_of(const gr::Shape& shape, double w, double h, double d) {
  std::vector<Vec3> m;
  for (int32_t b = 0; b < shape.bones; ++b) {
    const gr::JointDef& p = shape.joint[shape.bone[b].a];
    const gr::JointDef& q = shape.joint[shape.bone[b].b];
    for (int32_t i = 0; i <= 4; ++i) {
      const double t = i / 4.0;
      const Vec3 c{(p.x + (q.x - p.x) * t) * w, (p.y + (q.y - p.y) * t) * h,
                   (p.z + (q.z - p.z) * t) * d};
      const double r = 0.04 * h;
      const Vec3 ring[4] = {{r, 0, 0}, {-r, 0, 0}, {0, 0, r}, {0, 0, -r}};
      for (const Vec3& o : ring) m.push_back({c.x + o.x, c.y + o.y, c.z + o.z});
    }
  }
  return m;
}

gr::Body dead_biped() {
  gr::Settings s;
  s.gravity = {0, -800, 0};
  const auto mesh = mesh_of(gr::biped(), 30, 56, 16);
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, gr::Frame{});
  return gr::make_body(gr::biped(), fit, {0, 0, 0}, s);
}

// The limit of `b` whose child is bone `child`.
int32_t limit_of(const gr::Body& b, int32_t child) {
  for (int32_t k = 0; k < b.limits; ++k)
    if (b.limit[k].child == child) return k;
  return -1;
}

double past(const gr::Body& b, int32_t k) { return gr::past_bound(b, k); }

// Whether bone `i` has a point lying on the world.
bool on_floor(const gr::Body& b, int32_t i) {
  const gr::BonePoints& bp = b.bone[i];
  for (const int32_t p : {int32_t{bp.a}, int32_t{bp.b}, int32_t{bp.front}, int32_t{bp.side}}) {
    const Vec3& n = b.touch_n[p];
    if (n.x != 0 || n.y != 0 || n.z != 0) return true;
  }
  return false;
}

// Bone `i`'s points other than `joint` turned by `q` about `joint`, its turn with them.
void wrench(gr::Body& b, int32_t i, int32_t joint, const gc::Quat& q) {
  const gr::BonePoints& bp = b.bone[i];
  const uint8_t pts[4] = {bp.a, bp.b, bp.front, bp.side};
  const Vec3 o = b.at[joint];
  for (const uint8_t p : pts) {
    if (p == joint) continue;
    const Vec3 r = gc::rotate(q, {b.at[p].x - o.x, b.at[p].y - o.y, b.at[p].z - o.z});
    b.at[p] = {o.x + r.x, o.y + r.y, o.z + r.z};
    b.last[p] = b.at[p];
  }
  b.turn[i] = gc::multiply(q, b.turn[i]);
}

Vec3 unit(const Vec3& a, const Vec3& b) {
  const Vec3 d{b.x - a.x, b.y - a.y, b.z - a.z};
  const double l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  return {d.x / l, d.y / l, d.z / l};
}

}  // namespace

TEST(a_turn_splits_into_its_swing_and_its_twist) {
  const Vec3 axis{0, -1, 0}, bend{0, 0, 1}, across{-1, 0, 0};
  const gc::Quat twist = gc::from_axis_angle(0, -1, 0, 30 * kPi / 180);
  gr::JointAngles a = gr::angles_of(twist, axis, axis, bend, across);
  CHECK(std::fabs(a.twist - 30) < 1e-9);
  CHECK(a.swing < 1e-9);
  // 40 degrees toward +z: a turn about -x for a bone pointing down.
  const gc::Quat swing = gc::from_axis_angle(-1, 0, 0, 40 * kPi / 180);
  a = gr::angles_of(gc::multiply(swing, twist), axis, axis, bend, across);
  CHECK(std::fabs(a.bend - 40) < 1e-9);
  CHECK(std::fabs(a.across) < 1e-9);
  CHECK(std::fabs(a.twist - 30) < 1e-9);
}

TEST(every_joint_of_a_biped_starts_inside_its_bounds) {
  const gr::Body b = dead_biped();
  CHECK(b.limits == 9);  // the neck, two thighs, two knees, two upper arms, two elbows
  for (int32_t k = 0; k < b.limits; ++k) CHECK(past(b, k) < 1e-9);
}

TEST(a_head_wrenched_round_turns_back_inside_ninety_degrees) {
  for (const double deg : {170.0, -170.0}) {
    gr::Body b = dead_biped();
    const int32_t k = limit_of(b, 1);
    CHECK(k >= 0);
    if (k < 0) return;
    const gr::BonePoints& head = b.bone[1];
    const Vec3 along = unit(b.at[head.a], b.at[head.b]);
    wrench(b, 1, head.a, gc::from_axis_angle(along.x, along.y, along.z, deg * kPi / 180));
    CHECK(std::fabs(gr::joint_angles(b, k).twist) > 160);
    gr::step_body(b, gr::World{});
    CHECK_MSG(std::fabs(gr::joint_angles(b, k).twist) < 92, "a head turns no more than 90");
  }
}

TEST(a_knee_forced_forward_and_an_elbow_forced_back_go_back_to_their_stops) {
  // Bone 4 is the left shin (it folds back only), 10 the left forearm (forward only); each is
  // forced 60 degrees the wrong way about the body's side.
  for (const int32_t child : {4, 10}) {
    gr::Body b = dead_biped();
    const int32_t k = limit_of(b, child);
    CHECK(k >= 0);
    if (k < 0) return;
    const double wrong = child == 4 ? 1 : -1;  // forward for the shin, back for the forearm
    const gr::BonePoints& c = b.bone[child];
    // A turn about -x swings a bone hanging down toward +z (forward).
    wrench(b, child, c.a, gc::from_axis_angle(-1, 0, 0, wrong * 60 * kPi / 180));
    CHECK(past(b, k) > 1);
    gr::step_body(b, gr::World{});
    const gr::JointAngles a = gr::joint_angles(b, k);
    CHECK_MSG(wrong * a.bend < 6, "back to a few degrees past straight");
  }
}

TEST(no_joint_leaves_its_bounds_through_a_fall_under_hard_blows) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  const Vec3 blows[] = {{0, 200, 900}, {700, 100, -300}, {-500, 400, 200}};
  for (const Vec3& blow : blows) {
    gr::Body b = dead_biped();
    gr::strike(b, b.at[2], blow);       // the head
    gr::strike(b, b.at[11], {blow.z, 0, blow.x});  // a hand, across
    double worst = 0;
    for (int i = 0; i < 2 * 120; ++i) {
      gr::step_body(b, world);
      // A joint whose bones lie on the floor is the floor's to hold; the rest are the limits'.
      for (int32_t k = 0; k < b.limits; ++k)
        if (!on_floor(b, b.limit[k].parent) && !on_floor(b, b.limit[k].child))
          worst = std::fmax(worst, past(b, k));
    }
    CHECK_MSG(worst < 12, "every joint off the floor within 12 degrees of its bounds each step");
  }
}

TEST(a_derived_hinge_forced_the_wrong_way_goes_back_to_its_stop) {
  const gr::SampleModel m = gr::sample_hinge();
  const gr::Rig rig = gr::derive_rig({m.frame, m.verts, m.triangles});
  CHECK(rig.derived);
  if (!rig.derived) return;
  const std::vector<Vec3> rest(m.frame.begin(), m.frame.begin() + m.verts);
  gr::Frame f;
  f.forward = {0, 0, 1};
  const gr::RigFit fit = gr::fit_rig(rig, rest, f);
  gr::Body b = gr::make_body(rig.shape, fit.fit, {0, 0, 0}, gr::Settings{});
  CHECK(b.limits == 1);
  if (b.limits != 1) return;
  const gr::JointLimit& l = b.limit[0];
  const double stop_side = l.mid_bend > 0 ? -1 : 1;  // toward the stop: away from the fold
  const gr::BonePoints& c = b.bone[l.child];
  // Straighten it and go 50 degrees past: the swing from straight toward the stop.
  const double now = gr::joint_angles(b, 0).bend;
  const double by = (stop_side * 50 - now) * kPi / 180;
  // In the rest space the swing along `bend` turns about centre x bend; at rest the bones lie as
  // in the rest space (the fit's orientations are the rest's), so the same axis in the world.
  const Vec3 ax{l.centre.y * l.bend.z - l.centre.z * l.bend.y,
                l.centre.z * l.bend.x - l.centre.x * l.bend.z,
                l.centre.x * l.bend.y - l.centre.y * l.bend.x};
  wrench(b, l.child, c.a, gc::from_axis_angle(ax.x, ax.y, ax.z, by));
  CHECK(stop_side * gr::joint_angles(b, 0).bend > 40);
  gr::step_body(b, gr::World{});
  CHECK_MSG(stop_side * gr::joint_angles(b, 0).bend < 8, "a derived hinge folds one way");
}

TEST(holding_the_joints_puts_no_energy_into_a_spinning_body) {
  // No gravity, no drag, no world: a body struck at its head and a foot spins and flails, its
  // joints hitting their stops again and again. A stop may take motion out, never put it in.
  gr::Settings set;
  set.gravity = {0, 0, 0};
  set.drag_per_s = 0;
  const auto mesh = mesh_of(gr::biped(), 30, 56, 16);
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, gr::Frame{});
  gr::Body b = gr::make_body(gr::biped(), fit, {0, 0, 0}, set);
  gr::strike(b, b.at[2], {300, 0, 200});
  gr::strike(b, b.at[5], {-300, 0, 100});
  const auto energy = [&b] {
    double e = 0;
    for (int32_t p = 0; p < b.points; ++p) {
      const Vec3 v{b.at[p].x - b.last[p].x, b.at[p].y - b.last[p].y, b.at[p].z - b.last[p].z};
      e += (v.x * v.x + v.y * v.y + v.z * v.z) / b.inv_mass[p];
    }
    return e;
  };
  gr::step_body(b, gr::World{});
  const double first = energy();
  double most = first, worst = 0;
  for (int i = 0; i < 3 * 120; ++i) {
    gr::step_body(b, gr::World{});
    most = std::fmax(most, energy());
    for (int32_t k = 0; k < b.limits; ++k) worst = std::fmax(worst, past(b, k));
  }
  CHECK_MSG(most < 1.2 * first, "the motion's energy never grows past a fifth over the blow's");
  CHECK_MSG(worst < 3, "every joint within 3 degrees of its bounds while it spins");
}
