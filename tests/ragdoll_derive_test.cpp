// engine/ragdoll's rig derived from a model's frames: the best rigid motion is found back; a hinge
// splits into its two tubes with the joint at the hinge and a range that holds its fold; a limb of
// three splits into a chain; a walking figure splits into its ten limbs, rooted at the torso, each
// joint at its pivot; a breathing blob does not split; the rig fitted to a pose puts its joints
// where the pose has them; a body made from the rig falls, sleeps and keeps its skin whole, closer
// to the death pose's edges than the generic biped's skin; the derivation is the same bits twice.
//
// ge:summary Test: ragdoll rigs derived from animation frames: parts, joints, tree, fit, fall
// ge:keywords test ragdoll derive rig parts joints hinge limb figure blob stretch best_motion
// ge:skill assets testing
#include <cmath>
#include <cstring>
#include <map>
#include <span>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/derive.hpp"
#include "ragdoll/samples.hpp"
#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"

namespace {

namespace gr = ge::ragdoll;
using gr::Vec3;

double dist(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

gr::Animation anim_of(const gr::SampleModel& m) { return {m.frame, m.verts, m.triangles}; }

// The rig of the frames alone: the tree of parts, the human skeleton not tried.
gr::Rig tree_of(const gr::SampleModel& m) {
  gr::Derive d;
  d.anatomy = false;
  return gr::derive_rig(anim_of(m), d);
}

// The share of vertices whose part is the one most of their limb went to, and whether every limb's
// most went to a part of its own.
double agreement(const gr::SampleModel& m, const gr::Rig& rig, bool* one_to_one) {
  std::vector<std::map<int, int>> votes(m.limbs);
  for (int32_t v = 0; v < m.verts; ++v) ++votes[m.limb[v]][rig.part[v]];
  std::vector<int> major(m.limbs);
  std::vector<bool> used(rig.parts, false);
  *one_to_one = true;
  int agree = 0;
  for (int32_t l = 0; l < m.limbs; ++l) {
    int best = -1, n = 0;
    for (const auto& [p, c] : votes[l])
      if (c > n) n = c, best = p;
    major[l] = best;
    agree += n;
    if (used[best]) *one_to_one = false;
    used[best] = true;
  }
  return static_cast<double>(agree) / m.verts;
}

// The part most of limb `l` went to.
int part_of_limb(const gr::SampleModel& m, const gr::Rig& rig, int32_t l) {
  std::map<int, int> votes;
  for (int32_t v = 0; v < m.verts; ++v)
    if (m.limb[v] == l) ++votes[rig.part[v]];
  int best = -1, n = 0;
  for (const auto& [p, c] : votes)
    if (c > n) n = c, best = p;
  return best;
}

// The joint between part `a` and part `b`, or -1.
int joint_between(const gr::Rig& rig, int a, int b) {
  for (int32_t j = 0; j < rig.shape.joints; ++j)
    if (rig.joint_parts[j] == 2 && ((rig.joint_part[j][0] == a && rig.joint_part[j][1] == b) ||
                                    (rig.joint_part[j][0] == b && rig.joint_part[j][1] == a)))
      return j;
  return -1;
}

std::span<const Vec3> frame_of(const gr::SampleModel& m, int32_t f) {
  return std::span<const Vec3>(m.frame).subspan(static_cast<size_t>(f) * m.verts, m.verts);
}

TEST(the_best_motion_finds_a_turn_and_shift_back) {
  ge::core::Rng rng = ge::core::make_rng(7);
  std::vector<Vec3> from, to;
  const ge::core::Quat q = [] {
    ge::core::Quat r = ge::core::from_axis_angle(0.48, 0.6, 0.64, 1.1);
    ge::core::normalize(r);
    return r;
  }();
  for (int i = 0; i < 30; ++i) {
    const Vec3 p{ge::core::range(rng, -5, 5), ge::core::range(rng, -5, 5),
                 ge::core::range(rng, -5, 5)};
    from.push_back(p);
    const Vec3 r = ge::core::rotate(q, p);
    to.push_back({r.x + 3, r.y - 2, r.z + 7});
  }
  const gr::Motion m = gr::best_motion(from, to);
  double worst = 0;
  for (size_t i = 0; i < from.size(); ++i)
    worst = std::fmax(worst, dist(gr::apply(m, from[i]), to[i]));
  CHECK_MSG(worst < 1e-9, "the best motion carries every point onto its image");
}

TEST(a_hinge_splits_into_its_two_tubes_with_the_joint_at_the_hinge) {
  const gr::SampleModel m = gr::sample_hinge();
  const gr::Rig rig = tree_of(m);
  CHECK_MSG(rig.derived, rig.why);
  CHECK(rig.parts == 2);
  bool one = false;
  CHECK(agreement(m, rig, &one) > 0.95);
  CHECK(one);
  const int j = joint_between(rig, part_of_limb(m, rig, 0), part_of_limb(m, rig, 1));
  CHECK(j >= 0);
  if (j >= 0) CHECK_MSG(dist(rig.joint_rest[j], m.pivot[1]) < 0.6, "the joint sits at the hinge");
  // The fold reaches 0..1.6 rad: the angle at the joint 88..180 degrees; the range holds it.
  CHECK(rig.shape.limits == 1);
  if (rig.shape.limits == 1) {
    CHECK(rig.shape.limit[0].min_deg < 88);
    CHECK(rig.shape.limit[0].max_deg > 175);
  }
  CHECK(rig.mismatch < 0.012);
}

TEST(a_limb_of_three_splits_into_a_chain) {
  const gr::SampleModel m = gr::sample_limb();
  const gr::Rig rig = tree_of(m);
  CHECK_MSG(rig.derived, rig.why);
  CHECK(rig.parts == 3);
  bool one = false;
  CHECK(agreement(m, rig, &one) > 0.95);
  CHECK(one);
  for (int32_t l = 1; l < 3; ++l) {
    const int j = joint_between(rig, part_of_limb(m, rig, l - 1), part_of_limb(m, rig, l));
    CHECK_MSG(j >= 0, "each tube is jointed to the one before it");
    if (j >= 0) CHECK(dist(rig.joint_rest[j], m.pivot[l]) < 0.8);
  }
  CHECK(rig.shape.bones <= gr::kMaxBones);
}

TEST(a_walking_figure_splits_into_its_limbs_rooted_at_the_torso) {
  const gr::SampleModel m = gr::sample_figure();
  const gr::Rig rig = tree_of(m);
  CHECK_MSG(rig.derived, rig.why);
  CHECK(rig.parts == m.limbs);
  bool one = false;
  CHECK(agreement(m, rig, &one) > 0.9);
  CHECK(one);
  CHECK_MSG(rig.parent[part_of_limb(m, rig, 0)] == -1, "the torso is the root");
  for (int32_t l = 1; l < m.limbs; ++l) {
    const int p = part_of_limb(m, rig, l);
    CHECK_MSG(rig.parent[p] == part_of_limb(m, rig, m.parent[l]), "each limb hangs off its parent");
    const int j = joint_between(rig, p, part_of_limb(m, rig, m.parent[l]));
    CHECK(j >= 0);
    // A limb's joint is free along a hinge's axis; it sits near the pivot, drawn to the skin.
    if (j >= 0) CHECK_MSG(dist(rig.joint_rest[j], m.pivot[l]) < 2.5, "the joint is at the pivot");
  }
  CHECK(rig.shape.bones <= gr::kMaxBones);
  CHECK(rig.shape.joints <= gr::kMaxJoints);
}

TEST(a_breathing_blob_does_not_split) {
  const gr::SampleModel m = gr::sample_blob();
  const gr::Rig rig = tree_of(m);
  CHECK(!rig.derived);
  CHECK(std::strlen(rig.why) > 0);
}

TEST(models_without_frames_or_triangles_are_refused_with_a_reason) {
  const gr::SampleModel m = gr::sample_hinge();
  gr::Animation a = anim_of(m);
  a.triangles = {};
  CHECK(!gr::derive_rig(a).derived);
  a = anim_of(m);
  a.frames = frame_of(m, 0);
  CHECK(!gr::derive_rig(a).derived);
  a = anim_of(m);
  a.verts = m.verts + 1;
  CHECK(!gr::derive_rig(a).derived);
}

TEST(the_rig_fitted_to_a_pose_puts_its_joints_where_the_pose_has_them) {
  const gr::SampleModel m = gr::sample_figure();
  const gr::Rig rig = tree_of(m);
  CHECK(rig.derived);
  // In a later frame, each limb's joint is where the truth's pivot went (its limb's motion).
  const int32_t f = 17;
  const auto pose = frame_of(m, f);
  const gr::RigFit fit = gr::fit_rig(rig, pose, gr::Frame{});
  for (int32_t l = 1; l < m.limbs; ++l) {
    const int p = part_of_limb(m, rig, l);
    const int j = joint_between(rig, p, part_of_limb(m, rig, m.parent[l]));
    if (j < 0) continue;
    std::vector<Vec3> from, to;
    for (int32_t v = 0; v < m.verts; ++v)
      if (m.limb[v] == l) from.push_back(m.frame[v]), to.push_back(pose[v]);
    const Vec3 want = gr::apply(gr::best_motion(from, to), rig.joint_rest[j]);
    CHECK(dist(fit.fit.joint[j], want) < 0.5);
  }
  CHECK(fit.bone.size() == static_cast<size_t>(m.verts));
}

Vec3 minus(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot3(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// How far the far end of limit `l`'s child leans off its parent's line, of its length, toward the
// side away from the parent's front fin (where a derived hinge folds).
double lean_toward(const gr::Body& b, const gr::LimitDef& l) {
  const gr::BonePoints& p = b.bone[l.parent];
  const gr::BonePoints& c = b.bone[l.child];
  const int32_t j = (p.a == c.a || p.a == c.b) ? p.a : p.b;
  const int32_t pf = j == p.a ? p.b : p.a, cf = j == c.a ? c.b : c.a;
  Vec3 line = minus(b.at[j], b.at[pf]);
  const double ll = std::sqrt(dot3(line, line));
  line = {line.x / ll, line.y / ll, line.z / ll};
  const Vec3 v = minus(b.at[cf], b.at[j]);
  const double along = dot3(v, line);
  const Vec3 off{v.x - line.x * along, v.y - line.y * along, v.z - line.z * along};
  const Vec3 fin = minus(b.at[p.front], b.at[j]);
  const double fa = dot3(fin, line);
  Vec3 n{line.x * fa - fin.x, line.y * fa - fin.y, line.z * fa - fin.z};
  const double nn = std::sqrt(dot3(n, n));
  n = {n.x / nn, n.y / nn, n.z / nn};
  return dot3(off, n) / std::sqrt(dot3(v, v));
}

TEST(a_derived_hinge_folds_only_the_way_its_animation_folds) {
  const gr::SampleModel m = gr::sample_hinge();
  const gr::Rig rig = tree_of(m);
  CHECK(rig.shape.limits == 1);
  if (rig.shape.limits != 1) return;
  const gr::LimitDef& l = rig.shape.limit[0];
  CHECK_MSG(l.hinge == 1, "a joint the frames fold one way only is a hinge");
  const Vec3 fold = l.fold;
  CHECK(std::fabs(dot3(fold, fold) - 1) < 1e-9);
  for (const double way : {-1.0, 1.0}) {
    // The creature faces the way the joint folds: the body's forward alone would make it a knee
    // that folds the other way.
    gr::Frame facing;
    facing.forward = fold;
    facing.up = std::fabs(fold.y) < 0.9 ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    const gr::RigFit fit = gr::fit_rig(rig, rig.rest, facing);
    gr::Settings set;
    set.gravity = {0, 0, 0};
    gr::Body b = gr::make_body(rig.shape, fit.fit, {0, 0, 0}, set);
    const gr::BonePoints& c = b.bone[l.child];
    const gr::BonePoints& p = b.bone[l.parent];
    const int32_t tip = (c.a == p.a || c.a == p.b) ? c.b : c.a;
    gr::strike(b, b.at[tip], {fold.x * way * 400, fold.y * way * 400, fold.z * way * 400});
    double least = 1, most = -1;
    gr::BoxWorld w;
    const gr::World world = gr::world_of(w);
    for (int s = 0; s < 120; ++s) {
      gr::step_body(b, world);
      const double lean = lean_toward(b, l);
      least = std::fmin(least, lean), most = std::fmax(most, lean);
    }
    if (way < 0) CHECK_MSG(least > -0.1, "struck against its fold, it stops near straight");
    if (way > 0) CHECK_MSG(most > 0.3, "struck along its fold, it folds");
  }
}

TEST(a_derived_hinge_that_died_folded_the_other_way_is_left_free) {
  const gr::SampleModel m = gr::sample_hinge();
  const gr::Rig rig = tree_of(m);
  CHECK(rig.shape.limits == 1);
  if (rig.shape.limits != 1) return;
  const gr::LimitDef& l = rig.shape.limit[0];
  const int32_t pp = rig.part_of[l.parent], cp = rig.part_of[l.child];
  int32_t joint = -1;
  for (int32_t j = 0; j < rig.shape.joints; ++j)
    if (rig.joint_parts[j] == 2 && ((rig.joint_part[j][0] == pp && rig.joint_part[j][1] == cp) ||
                                    (rig.joint_part[j][0] == cp && rig.joint_part[j][1] == pp)))
      joint = j;
  CHECK(joint >= 0);
  if (joint < 0) return;
  // The child part turned about the joint to lie as far against its fold as the rest lies along
  // it, and a little more: a pose the animation never showed.
  const Vec3 at = rig.joint_rest[joint], fold = l.fold;
  std::vector<Vec3> pose = rig.rest;
  for (size_t v = 0; v < pose.size(); ++v) {
    if (rig.part[v] != cp) continue;
    const double off = dot3(minus(pose[v], at), fold);
    const Vec3 rel = minus(pose[v], at);
    const double along = std::sqrt(std::fmax(0.0, dot3(rel, rel) - off * off));
    const double push = -std::fmax(std::fabs(off), 0.4 * along) - off;
    pose[v] = {pose[v].x + fold.x * push, pose[v].y + fold.y * push, pose[v].z + fold.z * push};
  }
  gr::Frame facing;
  facing.forward = fold;
  facing.up = std::fabs(fold.y) < 0.9 ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
  gr::Settings set;
  set.gravity = {0, 0, 0};
  gr::Body straight = gr::make_body(rig.shape, gr::fit_rig(rig, rig.rest, facing).fit, {}, set);
  CHECK_MSG(straight.folds == 1, "a body that died as its animation stands is held to the fold");
  gr::Body b = gr::make_body(rig.shape, gr::fit_rig(rig, pose, facing).fit, {0, 0, 0}, set);
  CHECK_MSG(b.folds == 0, "a body that died folded against its fold keeps the joint free");
  const double start = lean_toward(b, l);
  CHECK(start < -0.1);
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  for (int s = 0; s < 60; ++s) gr::step_body(b, world);
  CHECK_MSG(lean_toward(b, l) < start * 0.5, "nothing throws the limb across");
}

// The worst stretch of the mesh's own edges against their lengths in `bound`.
double worst_stretch(const gr::SampleModel& m, std::span<const Vec3> bound,
                     const std::vector<Vec3>& posed) {
  double worst = 0;
  for (size_t t = 0; t + 2 < m.triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = m.triangles[t + e], j = m.triangles[t + (e + 1) % 3];
      const double l0 = dist(bound[i], bound[j]);
      if (l0 <= 0) continue;
      worst = std::fmax(worst, dist(posed[i], posed[j]) / l0);
    }
  return worst;
}

TEST(a_body_of_the_derived_rig_falls_sleeps_and_keeps_its_skin_whole) {
  const gr::SampleModel m = gr::sample_figure();
  const gr::Rig rig = tree_of(m);
  CHECK(rig.derived);
  gr::Settings set;
  set.gravity = {0, -800, 0};
  const auto pose = frame_of(m, 9);
  std::vector<Vec3> lifted(pose.begin(), pose.end());
  for (Vec3& p : lifted) p.y += 2;
  const gr::RigFit fit = gr::fit_rig(rig, lifted, gr::Frame{});
  gr::Body b = gr::make_body(rig.shape, fit.fit, {0, 0, 0}, set);
  const gr::Skin skin = gr::bind_rig(b, fit, lifted, {}, m.triangles);
  gr::strike(b, {0, 40, -3}, {0, 40, 320});
  // The generic biped over the same pose, its skin bound the generic way.
  gr::Body g =
      gr::make_body(gr::biped(), gr::fit_shape(gr::biped(), lifted, gr::Frame{}), {0, 0, 0}, set);
  const gr::Skin gskin = gr::bind_skin(g, lifted, {}, m.triangles);
  gr::strike(g, {0, 40, -3}, {0, 40, 320});
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  std::vector<Vec3> posed(m.verts), gposed(m.verts);
  double worst = 0, gworst = 0, low = 1e300;
  for (int s = 0; s < 6 * 120; ++s) {
    gr::step_body(b, world);
    gr::step_body(g, world);
    gr::pose_skin(b, skin, posed, {});
    gr::pose_skin(g, gskin, gposed, {});
    worst = std::fmax(worst, worst_stretch(m, lifted, posed));
    gworst = std::fmax(gworst, worst_stretch(m, lifted, gposed));
    if (s > 60)
      for (int32_t i = 0; i < b.points; ++i) low = std::fmin(low, b.at[i].y - b.radius[i]);
  }
  CHECK_MSG(b.asleep, "the derived body comes to rest");
  CHECK_MSG(low > -1, "no point of it lies through the floor");
  CHECK_MSG(worst < 1.8, "no edge of its skin stretches past 1.8 times");
  CHECK_MSG(worst < gworst, "its skin stretches less than the generic biped's");
}

TEST(the_derived_figure_lies_on_its_skin_not_in_it) {
  // The skin bulges past the balls at its bones' ends (a chest wider than the girth, a hand on the
  // hip): without skin balls it lay up to 3.7 units (of 56) through the floor at rest.
  const gr::SampleModel m = gr::sample_figure();
  const gr::Rig rig = tree_of(m);
  CHECK(rig.derived);
  for (const int32_t f : {9, 20, 33}) {
    double sink[2] = {0, 0}, rest[2] = {0, 0};
    for (int with = 0; with < 2; ++with) {
      const auto pose = frame_of(m, f);
      std::vector<Vec3> lifted(pose.begin(), pose.end());
      for (Vec3& p : lifted) p.y += 2;
      gr::RigFit fit = gr::fit_rig(rig, lifted, gr::Frame{});
      if (with == 0) gr::add_probes(rig.shape, fit.fit, lifted, fit.bone, 1e9);  // none
      int32_t probes = 0;
      for (int32_t i = 0; i < rig.shape.bones; ++i) probes += fit.fit.probes[i];
      CHECK_MSG(with == 0 ? probes == 0 : probes > 0, "skin balls only where asked");
      gr::Settings set;
      set.gravity = {0, -800, 0};
      gr::Body b = gr::make_body(rig.shape, fit.fit, {0, 0, 0}, set);
      CHECK(b.points <= gr::kMaxPoints);
      const gr::Skin skin = gr::bind_rig(b, fit, lifted, {}, m.triangles);
      gr::strike(b, {0, 40, -3}, {0, 40, 320});
      gr::BoxWorld w;
      const gr::World world = gr::world_of(w);
      std::vector<Vec3> posed(m.verts);
      for (int s = 0; s < 6 * 120; ++s) {
        gr::step_body(b, world);
        gr::pose_skin(b, skin, posed, {});
        rest[with] = 0;
        for (const Vec3& p : posed) {
          sink[with] = std::fmax(sink[with], -p.y);
          rest[with] = std::fmax(rest[with], -p.y);
        }
      }
      CHECK_MSG(b.asleep, "the body comes to rest");
    }
    CHECK_MSG(rest[1] < 0.2, "at rest no skin lies through the floor");
    CHECK_MSG(sink[1] < sink[0],
              "the skin balls keep the skin out better than the end balls alone");
  }
}

TEST(a_tie_keeps_skin_between_parts_two_joints_apart_inside_the_animations_reach) {
  // The figure's right hand rests on its hip: the mesh joins the forearm to the torso, the tree
  // does not. Thrown hard, the two bends between (shoulder, elbow), each inside its range, pulled
  // that skin to 24.7 units against the frames' 20.1 at most.
  const gr::SampleModel m = gr::sample_figure();
  const gr::Rig rig = tree_of(m);
  CHECK(rig.derived);
  CHECK_MSG(rig.ties.size() == 1, "one tie: the hand on the hip");
  if (rig.ties.size() != 1) return;
  const gr::Rig::Tie tie = rig.ties[0];
  CHECK(rig.part[tie.a] != rig.part[tie.b]);
  double longest[2] = {0, 0};
  for (int with = 0; with < 2; ++with) {
    const auto pose = frame_of(m, 9);
    std::vector<Vec3> lifted(pose.begin(), pose.end());
    for (Vec3& p : lifted) p.y += 2;
    gr::RigFit fit = gr::fit_rig(rig, lifted, gr::Frame{});
    CHECK(fit.fit.ties == 1);
    if (with == 0) fit.fit.ties = 0;
    gr::Settings set;
    set.gravity = {0, -800, 0};
    gr::Body b = gr::make_body(rig.shape, fit.fit, {0, 0, 0}, set);
    const gr::Skin skin = gr::bind_rig(b, fit, lifted, {}, m.triangles);
    gr::strike(b, {0, 40, -3}, {360, 40, 1200});
    gr::BoxWorld w;
    const gr::World world = gr::world_of(w);
    std::vector<Vec3> posed(m.verts);
    for (int s = 0; s < 6 * 120; ++s) {
      gr::step_body(b, world);
      gr::pose_skin(b, skin, posed, {});
      const Vec3 d{posed[tie.a].x - posed[tie.b].x, posed[tie.a].y - posed[tie.b].y,
                   posed[tie.a].z - posed[tie.b].z};
      longest[with] = std::fmax(longest[with], std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
    }
  }
  CHECK_MSG(longest[0] > 1.1 * tie.hi, "untied, the blow pulls that skin past the frames' reach");
  CHECK_MSG(longest[1] < 1.03 * tie.hi, "tied, it stays inside it");
}

TEST(the_human_skeleton_fits_the_figure_with_its_spine_near_the_back) {
  const gr::SampleModel m = gr::sample_figure();
  gr::Animation a = anim_of(m);
  a.forward = {0, 0, 1};
  const gr::Rig rig = gr::derive_rig(a);
  CHECK_MSG(rig.derived && rig.anatomical, rig.why);
  if (!rig.anatomical) return;
  CHECK(rig.parts == 11);
  CHECK_MSG(rig.parent[rig.part_of[0]] == -1, "the pelvis is the root");
  auto at = [&](const char* name) {
    for (int32_t j = 0; j < rig.shape.joints; ++j)
      if (std::strcmp(rig.shape.joint[j].name, name) == 0) return rig.joint_rest[j];
    return Vec3{1e9, 1e9, 1e9};
  };
  // Up the body in order: feet, knees, hips, pelvis, chest, neck, head.
  CHECK(at("foot_r").y < at("knee_r").y && at("knee_r").y < at("hip_r").y);
  CHECK(at("hip_l").y < at("chest").y && at("pelvis").y < at("waist").y);
  CHECK(at("chest").y < at("neck").y && at("neck").y < at("head").y);
  // The sides apart: the right hip, knee and shoulder on one side of the middle, the left's on the
  // other (the figure faces +z, so its right is -x).
  CHECK(at("hip_r").x < at("pelvis").x && at("hip_l").x > at("pelvis").x);
  CHECK(at("shoulder_r").x < at("chest").x && at("shoulder_l").x > at("chest").x);
  // Seen from in front, the spine is one straight line and the shoulders sit square on it.
  auto off_line = [&](const char* name) {
    const Vec3 p = at("pelvis"), n = at("neck"), q = at(name);
    return q.x - (p.x + (n.x - p.x) * (q.y - p.y) / (n.y - p.y));  // the side is x
  };
  CHECK_MSG(std::fabs(off_line("waist")) < 1e-6 && std::fabs(off_line("chest")) < 1e-6,
            "the waist and the chest on the line from the pelvis to the neck");
  CHECK_MSG(std::fabs((at("shoulder_r").x + at("shoulder_l").x) / 2 - at("chest").x) < 1e-6,
            "the shoulders centred on the top of the spine");
  // The spine behind the trunk's middle: the waist nearer the back than the front.
  double back = 1e300, front = -1e300;
  const Vec3 w = at("waist");
  for (int32_t v = 0; v < m.verts; ++v)
    if (std::fabs(m.frame[v].y - w.y) < 2 && std::fabs(m.frame[v].x - w.x) < 6)
      back = std::fmin(back, m.frame[v].z), front = std::fmax(front, m.frame[v].z);
  CHECK_MSG((w.z - back) / (front - back) < 0.45, "the spine sits toward the back");
  // Told nothing of its facing, the figure keeps the tree of parts.
  const gr::Rig untold = gr::derive_rig(anim_of(m));
  CHECK(untold.derived && !untold.anatomical);
  CHECK(untold.parts == m.limbs);
}

TEST(a_rig_is_the_same_bits_twice) {
  const gr::SampleModel m = gr::sample_figure(24);
  gr::Animation anim = anim_of(m);
  anim.forward = {0, 0, 1};
  const gr::Rig a = gr::derive_rig(anim), b = gr::derive_rig(anim);
  CHECK(a.anatomical);
  CHECK(a.part == b.part);
  CHECK(a.shape.joints == b.shape.joints);
  for (int32_t j = 0; j < a.shape.joints; ++j) {
    CHECK_BITS(a.joint_rest[j].x, b.joint_rest[j].x);
    CHECK_BITS(a.joint_rest[j].y, b.joint_rest[j].y);
    CHECK_BITS(a.joint_rest[j].z, b.joint_rest[j].z);
  }
}

}  // namespace
