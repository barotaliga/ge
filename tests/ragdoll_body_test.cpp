// engine/ragdoll: a biped fitted to a standing mesh keeps its joints in order; dropped with no
// blow it folds onto the floor and sleeps there, nothing through the floor, every bone its length;
// a blow from behind throws it forward and one from the front backward; knees never bend the
// wrong way; a step ledge is not fallen through; the mesh bound at death poses back onto itself;
// a sleeping body stands still until struck; every built-in shape fits and falls; a landing dies
// away without ringing; bones keep their length through a blast; a body lying on the floor does not
// crawl along it; a body made with its feet in the floor is put out, not thrown; a blast off the
// centre spins the body and one through it barely does, and the head bone turns with it. A set of
// deaths is held bit for bit by tests/golden/ragdoll_body.txt.
//
// ge:summary Test: ragdoll fit, fall, sleep, blows, hinges, ledge, skin round trip; golden
// ge:keywords test ragdoll body fit fall sleep strike hinge skin golden box-world wobble crawl
// ge:skill assets testing
#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "detail_support.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/head.hpp"
#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"

namespace {

namespace gr = ge::ragdoll;
using gr::Vec3;

// A creature's mesh standing at `at` facing +z: rings of points round every bone of `shape`,
// laid in a `w` x `h` x `d` box.
std::vector<Vec3> mesh_of(const gr::Shape& shape, const Vec3& at, double w, double h, double d) {
  std::vector<Vec3> m;
  for (int32_t b = 0; b < shape.bones; ++b) {
    const gr::JointDef& p = shape.joint[shape.bone[b].a];
    const gr::JointDef& q = shape.joint[shape.bone[b].b];
    for (int32_t i = 0; i <= 4; ++i) {
      const double t = i / 4.0;
      const Vec3 c{at.x + (p.x + (q.x - p.x) * t) * w, at.y + (p.y + (q.y - p.y) * t) * h,
                   at.z + (p.z + (q.z - p.z) * t) * d};
      const double r = 0.04 * h;
      const Vec3 ring[4] = {{r, 0, 0}, {-r, 0, 0}, {0, 0, r}, {0, 0, -r}};
      for (const Vec3& o : ring) m.push_back({c.x + o.x, c.y + o.y, c.z + o.z});
    }
  }
  return m;
}

gr::Settings quake_like() {
  gr::Settings s;
  s.gravity = {0, -800, 0};
  return s;
}

gr::Body dead_biped(const Vec3& velocity, const gr::Settings& s = quake_like()) {
  const auto mesh = mesh_of(gr::biped(), {0, 0, 0}, 30, 56, 16);
  gr::Frame f;
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, f);
  return gr::make_body(gr::biped(), fit, velocity, s);
}

void run(gr::Body& b, const gr::World& w, double seconds) {
  const int steps = static_cast<int>(std::lround(seconds / b.s.dt_s));
  for (int i = 0; i < steps; ++i) gr::step_body(b, w);
}

double lowest(const gr::Body& b) {
  double y = 1e300;
  for (int32_t i = 0; i < b.points; ++i)
    y = b.at[i].y - b.radius[i] < y ? b.at[i].y - b.radius[i] : y;
  return y;
}

double dist(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

}  // namespace

TEST(a_biped_fits_a_standing_mesh_in_order) {
  const auto mesh = mesh_of(gr::biped(), {5, 0, -3}, 30, 56, 16);
  gr::Frame f;
  f.origin = {5, 0, -3};
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, f);
  CHECK(std::fabs(fit.height - (0.93 - 0.03) * 56) < 1e-9);
  CHECK(fit.joint[2].y > fit.joint[1].y);    // head over chest
  CHECK(fit.joint[1].y > fit.joint[0].y);    // chest over pelvis
  CHECK(fit.joint[0].y > fit.joint[4].y);    // pelvis over a knee
  CHECK(fit.joint[4].y > fit.joint[5].y);    // knee over foot
  CHECK(fit.joint[11].x < fit.joint[14].x);  // the left hand on the left (-x)
  for (int32_t b = 0; b < gr::biped().bones; ++b) CHECK(fit.thickness[b] > 0);
}

TEST(dropped_with_no_blow_it_folds_onto_the_floor_and_sleeps) {
  gr::Body b = dead_biped({0, 0, 0});
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  std::vector<double> bone_len;
  bone_len.reserve(b.bones);
  for (int32_t i = 0; i < b.bones; ++i)
    bone_len.push_back(dist(b.at[b.bone[i].a], b.at[b.bone[i].b]));
  const double start = gr::centre_of(b).y;
  double floor_low = 0;
  for (int i = 0; i < 6 * 120; ++i) {
    gr::step_body(b, world);
    floor_low = lowest(b) < floor_low ? lowest(b) : floor_low;
  }
  CHECK_MSG(b.asleep, "a dead body on a flat floor must come to rest within 6 s");
  CHECK(gr::centre_of(b).y < 0.45 * start);
  CHECK_MSG(floor_low > -0.5, "no point sinks through the floor by more than half a unit");
  // Bones are put back in their shape every pass: at rest none is squashed by its own weight.
  for (int32_t i = 0; i < b.bones; ++i)
    CHECK(std::fabs(dist(b.at[b.bone[i].a], b.at[b.bone[i].b]) - bone_len[i]) <
          0.002 * bone_len[i]);
}

// The body's kinetic energy a unit of mass over the last step.
double energy(const gr::Body& b) {
  double e = 0, m = 0;
  for (int32_t i = 0; i < b.points; ++i) {
    const double mi = 1 / b.inv_mass[i];
    const double v = dist(b.at[i], b.last[i]) / b.s.dt_s;
    e += 0.5 * mi * v * v;
    m += mi;
  }
  return e / m;
}

TEST(a_landing_dies_away_without_ringing) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  for (double push : {320.0, -320.0}) {
    gr::Body b = dead_biped({0, 0, 0});
    gr::strike(b, b.at[1], {0, 40, push});
    double quiet_at = -1;
    bool rang = false;
    for (int i = 0; i < 3 * 120 && !b.asleep; ++i) {
      gr::step_body(b, world);
      const double e = energy(b);
      if (quiet_at < 0 && e < 0.5) quiet_at = b.t_s;
      if (quiet_at >= 0 && e >= 0.5) rang = true;
    }
    CHECK_MSG(quiet_at > 0 && quiet_at < 0.8, "a shot body is quiet within 0.8 s of its death");
    CHECK_MSG(!rang, "once quiet, a body's energy never rises again (no ringing, no rebound)");
  }
}

TEST(bones_keep_their_length_through_a_blast) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  gr::Body b = dead_biped({0, 0, 0});
  std::vector<double> len;
  len.reserve(b.bones);
  for (int32_t i = 0; i < b.bones; ++i) len.push_back(dist(b.at[b.bone[i].a], b.at[b.bone[i].b]));
  gr::strike(b, {3, 11, 0}, {0, 380, 60});
  double worst = 0;
  for (int i = 0; i < 3 * 120; ++i) {
    gr::step_body(b, world);
    for (int32_t k = 0; k < b.bones; ++k) {
      const double e = std::fabs(dist(b.at[b.bone[k].a], b.at[b.bone[k].b]) / len[k] - 1);
      worst = e > worst ? e : worst;
    }
  }
  CHECK_MSG(worst < 0.03, "no bone stretches past 3% landing from a blast");
}

TEST(a_body_lying_on_the_floor_does_not_crawl) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  for (const char* name : {"biped", "quadruped"}) {
    const gr::Shape& s = *gr::shape_by_name(name);
    const auto mesh = mesh_of(s, {0, 0, 0}, 30, 40, 50);
    gr::Settings set = quake_like();
    set.sleep_speed = 1e-9;  // never asleep: the body itself must keep still
    gr::Body b = gr::make_body(s, gr::fit_shape(s, mesh, gr::Frame{}), {0, 0, 0}, set);
    run(b, world, 2);
    const Vec3 c0 = gr::centre_of(b);
    run(b, world, 4);
    CHECK_MSG(dist(gr::centre_of(b), c0) < 0.5,
              std::string(name) + " lying on the floor moved half a unit or more in 4 s");
  }
}

TEST(a_blow_from_behind_throws_it_forward_and_from_the_front_back) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  gr::Body still = dead_biped({0, 0, 0});
  gr::Body fwd = dead_biped({0, 0, 0});
  gr::Body back = dead_biped({0, 0, 0});
  const Vec3 chest = fwd.at[1];
  gr::strike(fwd, chest, {0, 60, 300});
  gr::strike(back, chest, {0, 60, -300});
  run(still, world, 3);
  run(fwd, world, 3);
  run(back, world, 3);
  CHECK(gr::centre_of(fwd).z > gr::centre_of(still).z + 20);
  CHECK(gr::centre_of(back).z < gr::centre_of(still).z - 20);
}

// How far bone `child` has turned about its own length (at death `axis`) against bone `parent`
// since death, in degrees.
double twist_deg(const gr::Body& b, int32_t parent, int32_t child, const Vec3& axis) {
  const ge::core::Quat& p = b.turn[parent];
  ge::core::Quat r = ge::core::multiply(ge::core::Quat{-p.x, -p.y, -p.z, p.w}, b.turn[child]);
  if (r.w < 0) r = {-r.x, -r.y, -r.z, -r.w};
  const double along = r.x * axis.x + r.y * axis.y + r.z * axis.z;
  return 2 * std::atan2(along, r.w) * 180 / 3.14159265358979323846;
}

TEST(a_head_wrenched_round_turns_no_more_than_ninety_degrees) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  gr::Settings set = quake_like();
  set.gravity = {0, 0, 0};
  for (const double way : {-1.0, 1.0}) {
    gr::Body b = dead_biped({0, 0, 0}, set);
    const gr::BonePoints& head = b.bone[1];
    const Vec3 axis = [&] {
      const Vec3 d{b.at[head.b].x - b.at[head.a].x, b.at[head.b].y - b.at[head.a].y,
                   b.at[head.b].z - b.at[head.a].z};
      const double l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
      return Vec3{d.x / l, d.y / l, d.z / l};
    }();
    double most = 0;
    for (int i = 0; i < 2 * 120; ++i) {
      // Wrenched round every step for half a second: the front fin pushed round the head's line.
      if (i < 60) {
        const Vec3 f{b.at[head.front].x - b.at[head.a].x, b.at[head.front].y - b.at[head.a].y,
                     b.at[head.front].z - b.at[head.a].z};
        const Vec3 l{b.at[head.b].x - b.at[head.a].x, b.at[head.b].y - b.at[head.a].y,
                     b.at[head.b].z - b.at[head.a].z};
        const Vec3 round{l.y * f.z - l.z * f.y, l.z * f.x - l.x * f.z, l.x * f.y - l.y * f.x};
        const double n = std::sqrt(round.x * round.x + round.y * round.y + round.z * round.z);
        const double k = way * 40 / n;
        gr::strike(b, b.at[head.front], {round.x * k, round.y * k, round.z * k});
      }
      gr::step_body(b, world);
      most = std::fmax(most, std::fabs(twist_deg(b, 0, 1, axis)));
    }
    CHECK_MSG(most > 60, "the wrench turns the head");
    CHECK_MSG(most < 92, "a head turns no more than a quarter turn each way");
  }
}

// How far the head leans across the trunk (toward the trunk's side fin), in degrees.
double lean_deg(const gr::Body& b) {
  const gr::BonePoints& t = b.bone[0];
  const gr::BonePoints& h = b.bone[1];
  const Vec3 side{b.at[t.side].x - b.at[t.b].x, b.at[t.side].y - b.at[t.b].y,
                  b.at[t.side].z - b.at[t.b].z};
  const Vec3 up{b.at[h.b].x - b.at[h.a].x, b.at[h.b].y - b.at[h.a].y, b.at[h.b].z - b.at[h.a].z};
  const double c = (side.x * up.x + side.y * up.y + side.z * up.z) /
                   std::sqrt((side.x * side.x + side.y * side.y + side.z * side.z) *
                             (up.x * up.x + up.y * up.y + up.z * up.z));
  return 90 - std::acos(c) * 180 / 3.14159265358979323846;
}

TEST(a_joint_with_a_lean_leans_across_no_more_than_it_says) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  gr::Settings set = quake_like();
  set.gravity = {0, 0, 0};
  double most[2] = {0, 0}, most_side[2] = {0, 0};
  for (int32_t held = 0; held < 2; ++held) {
    gr::Shape shape = gr::biped();
    if (held) shape.limit[0].lean_deg = 7;
    const auto mesh = mesh_of(shape, {0, 0, 0}, 30, 56, 16);
    gr::Frame f;
    gr::Body b = gr::make_body(shape, gr::fit_shape(shape, mesh, f), {0, 0, 0}, set);
    const double start = lean_deg(b);
    const double side_start = dist(b.at[b.bone[0].side], b.at[b.bone[1].b]);
    const gr::BonePoints& t = b.bone[0];
    const gr::BonePoints& h = b.bone[1];
    const Vec3 side{b.at[t.side].x - b.at[t.b].x, b.at[t.side].y - b.at[t.b].y,
                    b.at[t.side].z - b.at[t.b].z};
    for (int i = 0; i < 2 * 120; ++i) {
      if (i < 60) gr::strike(b, b.at[h.b], {side.x * 40, side.y * 40, side.z * 40});
      gr::step_body(b, world);
      most[held] = std::fmax(most[held], std::fabs(lean_deg(b) - start));
      most_side[held] =
          std::fmax(most_side[held], std::fabs(dist(b.at[t.side], b.at[h.b]) - side_start));
    }
  }
  CHECK_MSG(most[0] > 40, "free, the push leans the head right across");
  CHECK_MSG(most_side[1] < 0.3 * most_side[0],
            "with a lean its far end keeps about as far from the trunk's side fin as it died");
  CHECK_MSG(most[1] < 0.5 * most[0], "so it leans across far less");
}

TEST(knees_never_bend_the_wrong_way) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  for (double kick : {-400.0, 400.0}) {
    gr::Body b = dead_biped({0, 0, 0});
    gr::strike(b, b.at[4], {0, 0, kick});  // the left knee, from behind or the front
    for (int i = 0; i < 3 * 120; ++i) {
      gr::step_body(b, world);
      for (int32_t thigh : {3, 6}) {
        const gr::BonePoints& t = b.bone[thigh];
        const gr::BonePoints& s = b.bone[thigh + 1];
        // The foot stays no nearer the thigh's front than the straight leg's foot would (eased).
        const Vec3 knee = b.at[t.b];
        const Vec3 hip = b.at[t.a];
        const double lc = dist(b.at[s.b], knee);
        const double lt = dist(knee, hip);
        const Vec3 straight{knee.x + (knee.x - hip.x) / lt * lc,
                            knee.y + (knee.y - hip.y) / lt * lc,
                            knee.z + (knee.z - hip.z) / lt * lc};
        CHECK(dist(b.at[s.b], b.at[t.front]) > 0.9 * dist(straight, b.at[t.front]));
      }
    }
  }
}

TEST(a_body_falling_on_a_step_lies_on_it_not_through_it) {
  gr::BoxWorld w;
  w.boxes = 1;
  w.box[0] = {{-40, 0, 5}, {40, 16, 60}};  // a step in front of it
  const gr::World world = gr::world_of(w);
  gr::Body b = dead_biped({0, 0, 0});
  gr::strike(b, b.at[1], {0, 0, 200});
  run(b, world, 4);
  for (int32_t i = 0; i < b.points; ++i) {
    const Vec3& p = b.at[i];
    const bool inside = p.x > -40 && p.x < 40 && p.y > 0 && p.y < 15.5 && p.z > 5.5 && p.z < 60;
    CHECK_MSG(!inside, "a point of the body ended inside the step");
  }
}

TEST(the_mesh_bound_at_death_poses_back_onto_itself) {
  const auto mesh = mesh_of(gr::biped(), {0, 0, 0}, 30, 56, 16);
  gr::Frame f;
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, f);
  const gr::Body b = gr::make_body(gr::biped(), fit, {0, 0, 0}, quake_like());
  std::vector<Vec3> normals(mesh.size(), Vec3{0, 1, 0});
  const gr::Skin skin = gr::bind_skin(b, mesh, normals);
  std::vector<Vec3> out(mesh.size()), nout(mesh.size());
  gr::pose_skin(b, skin, out, nout);
  for (size_t i = 0; i < mesh.size(); ++i) {
    CHECK(dist(out[i], mesh[i]) < 1e-9);
    CHECK(dist(nout[i], {0, 1, 0}) < 1e-9);
  }
}

// A figure as a game's model stands: a torso as wide as a chest and the arms hanging against its
// flanks, each a tube of rings round its middle. The flanks lie nearer the arms' axes than the
// spine's, so a bind by distance alone gave them to the arms and tore the torso into a sheet as
// the arms swung.
TEST(a_torso_with_arms_against_its_flanks_binds_to_the_trunk) {
  std::vector<Vec3> mesh;
  std::vector<int32_t> part;  // 0 the trunk, 1 an arm, 2 a leg
  constexpr double kH = 0.70710678118654752;
  constexpr double kRound[8][2] = {{1, 0},  {kH, kH},   {0, 1},  {-kH, kH},
                                   {-1, 0}, {-kH, -kH}, {0, -1}, {kH, -kH}};
  auto tube = [&](Vec3 a, Vec3 b, double rx, double rz, int32_t kind) {
    for (int32_t r = 0; r <= 6; ++r)
      for (const auto& d : kRound) {
        const double t = r / 6.0;
        mesh.push_back({a.x + (b.x - a.x) * t + rx * d[0], a.y + (b.y - a.y) * t,
                        a.z + (b.z - a.z) * t + rz * d[1]});
        part.push_back(kind);
      }
  };
  tube({0, 25, 0}, {0, 45, 0}, 6, 4, 0);
  tube({0, 45, 0}, {0, 55, 0.5}, 3.2, 3.4, 0);
  for (const double s : {-1.0, 1.0}) {
    tube({s * 3, 26, 0}, {s * 3.3, 14.5, 0.6}, 2.6, 2.6, 2);
    tube({s * 3.3, 14.5, 0.6}, {s * 3.3, 1, 0}, 2.1, 2.1, 2);
    tube({s * 8.4, 43.5, 0}, {s * 8.8, 33.5, 0}, 1.9, 1.9, 1);
    tube({s * 8.8, 33.5, 0}, {s * 9.2, 24.5, 1.2}, 1.6, 1.6, 1);
  }
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, gr::Frame{});
  const gr::Body b = gr::make_body(gr::biped(), fit, {0, 0, 0}, quake_like());
  const gr::Skin skin = gr::bind_skin(b, mesh, {});
  // The trunk's bones: the spine, the neck, the hips and collarbones held to it.
  auto trunk = [](int32_t bone) {
    return bone == 0 || bone == 1 || bone == 2 || bone == 5 || bone == 8 || bone == 11;
  };
  auto arm = [](int32_t bone) {  // its bones, or the collarbone at the shoulder
    return bone == 8 || bone == 9 || bone == 10 || bone == 11 || bone == 12 || bone == 13;
  };
  int32_t wrong = 0;
  for (size_t v = 0; v < mesh.size(); ++v) {
    const int32_t bone = skin.verts[v].bone[0];
    if (part[v] == 0 && !trunk(bone)) ++wrong;
    if (part[v] == 1 && !arm(bone)) ++wrong;
  }
  CHECK_MSG(wrong == 0, "a trunk vertex bound to a limb or an arm vertex to the trunk");
  // The arms' bones lie in the arms, outside the torso's flanks (6 units from the middle).
  for (const int32_t j : {10, 13}) CHECK(std::fabs(fit.joint[j].x) > 7.5);
}

// A figure whose hand rests on its hip, joined to it by a strip of skin (a model holding a gun at
// its hip). Bound one bone each, the strip tore into a long sheet as the arm swung away from the
// hip; given the triangles, the bind smooths the bones' shares across the strip and it eases over
// the gap. Tubes the mesh does not join (the arm and the chest beside it) keep their own bones.
TEST(a_strip_of_skin_joining_hand_and_hip_stretches_rather_than_tears) {
  std::vector<Vec3> mesh;
  std::vector<uint32_t> tris;
  constexpr double kH = 0.70710678118654752;
  constexpr double kRound[8][2] = {{1, 0},  {kH, kH},   {0, 1},  {-kH, kH},
                                   {-1, 0}, {-kH, -kH}, {0, -1}, {kH, -kH}};
  auto tube = [&](Vec3 a, Vec3 b, double rx, double rz) {
    const auto base = static_cast<uint32_t>(mesh.size());
    for (uint32_t r = 0; r <= 6; ++r) {
      uint32_t k = 0;
      for (const auto& d : kRound) {
        const double t = r / 6.0;
        mesh.push_back({a.x + (b.x - a.x) * t + rx * d[0], a.y + (b.y - a.y) * t,
                        a.z + (b.z - a.z) * t + rz * d[1]});
        const uint32_t me = base + r * 8 + k, next = base + r * 8 + (k + 1) % 8;
        ++k;
        if (r == 0) continue;
        tris.insert(tris.end(), {me - 8, next - 8, next, me - 8, next, me});
      }
    }
    return base;
  };
  const uint32_t torso = tube({0, 25, 0}, {0, 45, 0}, 6, 4);
  tube({0, 45, 0}, {0, 55, 0.5}, 3.2, 3.4);
  uint32_t forearm = 0;
  for (const double s : {-1.0, 1.0}) {
    tube({s * 3, 26, 0}, {s * 3.3, 14.5, 0.6}, 2.6, 2.6);
    tube({s * 3.3, 14.5, 0.6}, {s * 3.3, 1, 0}, 2.1, 2.1);
    tube({s * 8.4, 43.5, 0}, {s * 8.8, 33.5, 0}, 1.9, 1.9);
    forearm = tube({s * 8.8, 33.5, 0}, {s * 9.2, 24.5, 1.2}, 1.6, 1.6);
  }
  // The right hand's last ring, its inner side (round 3, 4, 5), to the torso's lowest ring's right
  // flank (round 1, 0, 7).
  std::vector<std::pair<uint32_t, uint32_t>> strip;
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t a = forearm + 48 + 3 + i, b = a + 1;
    const uint32_t c = torso + (1 + 8 - i) % 8, d = torso + (1 + 8 - i - 1) % 8;
    tris.insert(tris.end(), {a, b, c, b, d, c});
    strip.insert(strip.end(), {{a, c}, {b, d}, {b, c}});
  }
  const gr::Fit fit = gr::fit_shape(gr::biped(), mesh, gr::Frame{});
  auto worst_after_a_blow = [&](std::span<const uint32_t> with) {
    gr::Body b = gr::make_body(gr::biped(), fit, {0, 0, 0}, quake_like());
    const gr::Skin skin = gr::bind_skin(b, mesh, {}, with);
    gr::BoxWorld w;
    const gr::World world = gr::world_of(w);
    gr::strike(b, {9, 30, 0}, {300, 100, 0});  // the right arm thrown out from the hip
    std::vector<Vec3> posed(mesh.size());
    double worst = 0;
    for (int i = 0; i < 240; ++i) {
      gr::step_body(b, world);
      gr::pose_skin(b, skin, posed, {});
      for (const auto& [p, q] : strip)
        worst = std::max(worst, dist(posed[p], posed[q]) / dist(mesh[p], mesh[q]));
    }
    return worst;
  };
  const double torn = worst_after_a_blow({}), eased = worst_after_a_blow(tris);
  CHECK_MSG(eased < 0.5 * torn, "the strip stretched " + std::to_string(eased) +
                                    " times with the triangles, " + std::to_string(torn) +
                                    " without; next: the shares are not smoothed across it");
  // The chest's flanks above the strip stay the trunk's: the arm hanging against them is near
  // them through the air, far from them over the skin.
  gr::Body b = gr::make_body(gr::biped(), fit, {0, 0, 0}, quake_like());
  const gr::Skin with = gr::bind_skin(b, mesh, {}, tris), without = gr::bind_skin(b, mesh, {});
  // The trunk's bones: the spine, the neck, the hips and collarbones held to it.
  auto trunk = [](int32_t bone) {
    return bone == 0 || bone == 1 || bone == 2 || bone == 5 || bone == 8 || bone == 11;
  };
  for (uint32_t v = torso + 24; v < torso + 56; ++v) {
    CHECK(trunk(without.verts[v].bone[0]));
    CHECK_MSG(trunk(with.verts[v].bone[0]), "flank vertex " + std::to_string(v - torso) +
                                                " went to bone " +
                                                std::to_string(with.verts[v].bone[0]));
  }
}

TEST(a_sleeping_body_stands_still_until_struck) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  gr::Body b = dead_biped({0, 0, 0});
  run(b, world, 6);
  CHECK(b.asleep);
  const uint64_t h = gr::body_hash(b, 0);
  run(b, world, 1);
  CHECK(gr::body_hash(b, 0) == h);
  gr::strike(b, b.at[2], {0, 200, 0});
  CHECK(!b.asleep);
  run(b, world, 0.1);
  CHECK(gr::body_hash(b, 0) != h);
}

TEST(every_shape_fits_and_falls_to_rest) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  for (const char* name : {"biped", "quadruped", "chain", "lump"}) {
    const gr::Shape* s = gr::shape_by_name(name);
    CHECK(s != nullptr);
    if (!s) continue;
    const auto mesh = mesh_of(*s, {0, 0, 0}, 30, 40, 50);
    const gr::Fit fit = gr::fit_shape(*s, mesh, gr::Frame{});
    gr::Body b = gr::make_body(*s, fit, {0, 0, 0}, quake_like());
    CHECK(b.points <= gr::kMaxPoints && b.links <= gr::kMaxLinks);
    run(b, world, 8);
    CHECK_MSG(b.asleep, std::string(name) + " did not come to rest in 8 s");
    CHECK(lowest(b) > -0.5);
  }
  CHECK(gr::shape_by_name("hydra") == nullptr);
}

TEST(a_set_of_deaths_is_held_bit_for_bit) {
  gr::BoxWorld w;
  w.boxes = 1;
  w.box[0] = {{-20, 0, 20}, {20, 24, 40}};
  const gr::World world = gr::world_of(w);
  struct Death {
    Vec3 velocity, at_share, impulse;
  };
  const Death deaths[] = {
      {{0, 0, 0}, {0, 0.7, 0}, {0, 0, 0}},
      {{0, 0, 120}, {0, 0.7, -0.2}, {0, 80, 400}},
      {{80, 0, 0}, {0.2, 0.9, 0}, {-300, 50, 0}},
      {{0, 200, 0}, {0, 0.3, 0.2}, {0, 0, -500}},
  };
  std::vector<std::vector<uint64_t>> got;
  for (const Death& d : deaths) {
    gr::Body b = dead_biped(d.velocity);
    gr::strike(b, {d.at_share.x * 30, d.at_share.y * 56, d.at_share.z * 16}, d.impulse);
    std::vector<uint64_t> row;
    for (double t : {0.25, 1.0, 3.0}) {
      run(b, world, t - b.t_s);
      row.push_back(gr::body_hash(b, 1469598103934665603ull));
    }
    row.push_back(b.asleep ? 1 : 0);
    got.push_back(row);
  }
  ge::test::check_golden("tests/golden/ragdoll_body.txt", got,
                         "per death: the body's hash at 0.25 s, 1 s and 3 s, then asleep "
                         "(ragdoll_body_test)",
                         "rewrite with GE_GOLDEN_WRITE=1 on the release build and say why in the "
                         "PR (skill: assets)");
}

TEST(a_body_made_with_its_feet_in_the_floor_is_put_out_not_thrown) {
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  // The mesh stands 4.5 units low, so the feet's balls start their radius deep in the floor, as a
  // game's figure does when its feet are at floor height.
  const auto mesh = mesh_of(gr::biped(), {0, -4.5, 0}, 30, 56, 16);
  gr::Body b = gr::make_body(gr::biped(), gr::fit_shape(gr::biped(), mesh, gr::Frame{}), {0, 0, 0},
                             quake_like());
  CHECK(lowest(b) < -2);
  const double c0 = gr::centre_of(b).y;
  double highest = -1e300, low = 1e300;
  for (int i = 0; i < 120; ++i) {
    gr::step_body(b, world);
    highest = gr::centre_of(b).y > highest ? gr::centre_of(b).y : highest;
    low = lowest(b) > -1e300 && i >= 40 && lowest(b) < low ? lowest(b) : low;
  }
  CHECK_MSG(highest < c0 + 5, "putting the feet out of the floor must not throw the body up");
  CHECK_MSG(low > -0.5, "by a third of a second the feet are out of the floor");
}

TEST(a_blast_off_the_centre_spins_the_body_and_the_head_turns_with_it) {
  // In empty space: the same blow at the head and at the feet spins the body opposite ways, about
  // the axis the blow's lever gives, harder than the blow at its centre of mass; the head bone's
  // turn since death follows.
  const gr::World space;
  gr::Settings s = quake_like();
  s.gravity = {0, 0, 0};
  gr::Body mid = dead_biped({0, 0, 0}, s);
  gr::Body top = dead_biped({0, 0, 0}, s);
  gr::Body low = dead_biped({0, 0, 0}, s);
  const int32_t head = gr::head_bone(gr::biped(), top, {0, 1, 0});
  CHECK_MSG(head == 1, "the biped's head bone is the one ending at its head joint");
  gr::strike(mid, gr::centre_of(mid), {0, 0, 300});
  gr::strike(top, top.at[top.bone[head].b], {0, 0, 300});
  gr::strike(low, low.at[low.bone[4].b], {0, 0, 300});  // the left foot
  gr::step_body(mid, space);
  gr::step_body(top, space);
  gr::step_body(low, space);
  const Vec3 wm = gr::spin_of(mid), wt = gr::spin_of(top), wl = gr::spin_of(low);
  // Struck at the top toward +z it pitches forward, about +x (right-handed, y up); at the feet,
  // back.
  CHECK_MSG(wt.x > 1 && wl.x < -1, "a blow at the head or the feet turns the body about its side");
  CHECK_MSG(wt.x > std::fabs(wm.x) && -wl.x > std::fabs(wm.x),
            "a blow off the centre turns the body harder than one at its centre of mass");
  run(top, space, 0.3);
  const gr::HeadPose hp = gr::head_pose(top, head);
  CHECK_MSG(hp.turn.w < 0.995, "the head bone has turned since death");
}
