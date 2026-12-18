// The built-in shapes' tables and the fit of a shape to a mesh: the box laid over the mesh's extent
// in the creature's frame, then two passes drawing each joint halfway to the points nearest it.
//
// ge:summary The built-in ragdoll shapes' tables and fit_shape's box and nearest-point passes
// ge:keywords ragdoll shape biped quadruped chain lump fit fit_shape joints bones thickness
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#include "ragdoll/shapes.hpp"

#include <cmath>
#include <limits>

#include "detail/vec.hpp"

namespace ge::ragdoll {

namespace {

using core::Vec3;
using detail::add;
using detail::cross;
using detail::dot;
using detail::mad;
using detail::mul;
using detail::sub;

// A body of a pelvis, a spine and a neck, two legs hung off the pelvis by short hip bones and two
// arms off the top of the spine by collarbones: the joint table is laid out the same for a biped
// and a quadruped, so their bones and limits are too.
// An anatomical limit, by the body's own words: how far the child swings forward, back, out from
// the body's middle and in toward it from where the shape lays it, and twists each way, in degrees.
struct Anatomy {
  uint8_t parent, child;
  double front, back, out, in, twist;  // front < 0: held at the pose it died in
};

// `a`'s limit in `s`'s unit box: the child's rest direction from the box, `bend` the box's forward
// off it (its up for a bone lying along the forward), and out and in turned onto +-across by which
// side of the middle the child lies.
LimitDef anatomical(const Shape& s, const Anatomy& a) {
  LimitDef d;
  d.parent = a.parent;
  d.child = a.child;
  if (a.front < 0) {
    d.rigid = true;
    return d;
  }
  const JointDef& j0 = s.joint[s.bone[a.child].a];
  const JointDef& j1 = s.joint[s.bone[a.child].b];
  d.axis = detail::normalized(Vec3{j1.x - j0.x, j1.y - j0.y, j1.z - j0.z});
  Vec3 bend = mad(Vec3{0, 0, 1}, d.axis, -d.axis.z);
  if (dot(bend, bend) < 0.09) bend = mad(Vec3{0, 1, 0}, d.axis, -d.axis.y);
  d.bend = detail::normalized(bend);
  const Vec3 across = cross(d.axis, d.bend);
  const double side = j1.x + j0.x;  // which side of the middle the child lies
  const bool out_is_across = side == 0 || (across.x > 0) == (side > 0);
  d.swing_deg = {a.front, a.back, out_is_across ? a.out : a.in, out_is_across ? a.in : a.out};
  d.twist_lo_deg = -a.twist;
  d.twist_hi_deg = a.twist;
  return d;
}

// A body of a pelvis, a spine and a neck, two legs hung off the pelvis by short hip bones and two
// arms off the top of the spine by collarbones: the joint table is laid out the same for a biped
// and a quadruped, so their bones are too; `limits` are each one's own.
Shape limbed(const char* name, const std::array<JointDef, 15>& joints,
             const std::array<Anatomy, 13>& limits) {
  Shape s;
  s.name = name;
  s.joints = 15;
  for (int32_t i = 0; i < 15; ++i) s.joint[i] = joints[i];
  // pelvis 0, chest 1, head 2, hip l/r 3 6, knee 4 7, foot 5 8, shoulder 9 12, elbow 10 13,
  // hand 11 14.
  const BoneDef bones[] = {
      {0, 1, 0.26},   {1, 2, 0.08},  {0, 3, 0.04},   {3, 4, 0.10},   {4, 5, 0.055},
      {0, 6, 0.04},   {6, 7, 0.10},  {7, 8, 0.055},  {1, 9, 0.03},   {9, 10, 0.03},
      {10, 11, 0.02}, {1, 12, 0.03}, {12, 13, 0.03}, {13, 14, 0.02},
  };
  s.bones = 14;
  for (int32_t i = 0; i < 14; ++i) s.bone[i] = bones[i];
  s.limits = 13;
  for (int32_t i = 0; i < 13; ++i) s.limit[i] = anatomical(s, limits[i]);
  return s;
}

// A person's joints, from where the biped's box lays them (legs hanging, arms hanging a little out):
// the neck nods 60 degrees and turns 90 each way; a thigh swings far forward, little back, out
// more than in, and twists 40; a knee folds back only, with almost no twist; an arm swings up
// forward and out, little back or across the chest, and turns 80; an elbow folds forward only, the
// forearm turning 80.
constexpr std::array<Anatomy, 13> kPerson = {{
    {0, 1, 60, 60, 40, 40, 90},   // the neck on the spine
    {0, 2, -1, 0, 0, 0, 0},       // the hips held to the spine
    {0, 5, -1, 0, 0, 0, 0},       //
    {2, 3, 90, 20, 35, 20, 30},  // a thigh on its hip
    {3, 4, 3, 145, 5, 5, 10},     // a knee
    {5, 6, 90, 20, 35, 20, 30},  //
    {6, 7, 3, 145, 5, 5, 10},     //
    {0, 8, -1, 0, 0, 0, 0},       // the collarbones held to the spine
    {0, 11, -1, 0, 0, 0, 0},      //
    {8, 9, 120, 40, 90, 25, 45},  // an upper arm on its collarbone
    {9, 10, 145, 3, 10, 10, 80},   // an elbow
    {11, 12, 120, 40, 90, 25, 45},
    {12, 13, 145, 3, 10, 10, 80},
}};

// A beast's joints: its legs swing both ways at every joint (a hock folds back, a stifle forward),
// so none is one-way; less sideways and less twist than a person's.
constexpr std::array<Anatomy, 13> kBeast = {{
    {0, 1, 60, 60, 45, 45, 60},
    {0, 2, -1, 0, 0, 0, 0},
    {0, 5, -1, 0, 0, 0, 0},
    {2, 3, 90, 60, 30, 20, 30},
    {3, 4, 100, 100, 10, 10, 15},
    {5, 6, 90, 60, 30, 20, 30},
    {6, 7, 100, 100, 10, 10, 15},
    {0, 8, -1, 0, 0, 0, 0},
    {0, 11, -1, 0, 0, 0, 0},
    {8, 9, 90, 60, 30, 20, 30},
    {9, 10, 100, 100, 10, 10, 15},
    {11, 12, 90, 60, 30, 20, 30},
    {12, 13, 100, 100, 10, 10, 15},
}};

Shape make_biped() {
  return limbed("biped",
                {{{"pelvis", 0, 0.50, 0},
                  {"chest", 0, 0.74, 0},
                  {"head", 0, 0.93, 0},
                  {"hip_l", -0.10, 0.48, 0},
                  {"knee_l", -0.11, 0.26, 0.02},
                  {"foot_l", -0.11, 0.03, 0},
                  {"hip_r", 0.10, 0.48, 0},
                  {"knee_r", 0.11, 0.26, 0.02},
                  {"foot_r", 0.11, 0.03, 0},
                  {"shoulder_l", -0.20, 0.77, 0},
                  {"elbow_l", -0.30, 0.60, 0},
                  {"hand_l", -0.33, 0.45, 0.05},
                  {"shoulder_r", 0.20, 0.77, 0},
                  {"elbow_r", 0.30, 0.60, 0},
                  {"hand_r", 0.33, 0.45, 0.05}}},
                kPerson);
}

Shape make_quadruped() {
  return limbed("quadruped",
                {{{"pelvis", 0, 0.62, -0.35},
                  {"chest", 0, 0.65, 0.25},
                  {"head", 0, 0.85, 0.46},
                  {"hip_l", -0.18, 0.60, -0.35},
                  {"knee_l", -0.18, 0.32, -0.38},
                  {"foot_l", -0.18, 0.02, -0.35},
                  {"hip_r", 0.18, 0.60, -0.35},
                  {"knee_r", 0.18, 0.32, -0.38},
                  {"foot_r", 0.18, 0.02, -0.35},
                  {"shoulder_l", -0.18, 0.62, 0.25},
                  {"elbow_l", -0.18, 0.32, 0.27},
                  {"paw_l", -0.18, 0.02, 0.27},
                  {"shoulder_r", 0.18, 0.62, 0.25},
                  {"elbow_r", 0.18, 0.32, 0.27},
                  {"paw_r", 0.18, 0.02, 0.27}}},
                kBeast);
}

Shape make_chain() {
  Shape s;
  s.name = "chain";
  s.joints = 5;
  const char* names[] = {"tail", "back", "middle", "front", "nose"};
  for (int32_t i = 0; i < 5; ++i) s.joint[i] = {names[i], 0, 0.5, -0.45 + 0.225 * i};
  s.bones = 4;
  for (int32_t i = 0; i < 4; ++i)
    s.bone[i] = {static_cast<uint8_t>(i), static_cast<uint8_t>(i + 1), 0.25};
  s.limits = 3;
  // A back that bends 60 degrees any way at each joint and twists 30.
  for (int32_t i = 0; i < 3; ++i)
    s.limit[i] = anatomical(
        s, {static_cast<uint8_t>(i), static_cast<uint8_t>(i + 1), 60, 60, 60, 60, 30});
  return s;
}

Shape make_lump() {
  Shape s;
  s.name = "lump";
  s.joints = 2;
  s.joint[0] = {"back", 0, 0.5, -0.35};
  s.joint[1] = {"front", 0, 0.5, 0.35};
  s.bones = 1;
  s.bone[0] = {0, 1, 1};
  return s;
}

// A free end's ball grows to the skin bound near it, but to no more than this times the bone's
// girth: 1.15 holds a sole's rim within a few hundredths of the height of the floor and keeps a
// lying body from rolling on its feet.
constexpr double kReachOverGirth = 1.15;

// Passes of the capsule fit; the last only measures the radii.
constexpr int32_t kCapsulePasses = 5;

// The distance from `p` to the segment a..b.
double segment_distance(const Vec3& p, const Vec3& a, const Vec3& b) {
  const Vec3 ab = sub(b, a);
  const double l2 = dot(ab, ab);
  double t = l2 > 0 ? dot(sub(p, a), ab) / l2 : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  return detail::length(sub(p, mad(a, ab, t)));
}

}  // namespace

int32_t nearest_capsule(const Shape& shape, const Fit& fit, const Vec3& p) {
  int32_t best = 0;
  double best_d = std::numeric_limits<double>::max();
  for (int32_t b = 0; b < shape.bones; ++b) {
    const double d = segment_distance(p, fit.joint[shape.bone[b].a], fit.joint[shape.bone[b].b]) /
                     fit.capsule[b];
    if (d < best_d) best_d = d, best = b;
  }
  return best;
}

const Shape& biped() {
  static const Shape s = make_biped();
  return s;
}
const Shape& quadruped() {
  static const Shape s = make_quadruped();
  return s;
}
const Shape& chain() {
  static const Shape s = make_chain();
  return s;
}
const Shape& lump() {
  static const Shape s = make_lump();
  return s;
}

const Shape* shape_by_name(std::string_view name) {
  for (const Shape* s : {&biped(), &quadruped(), &chain(), &lump()})
    if (name == s->name) return s;
  return nullptr;
}

Fit fit_shape(const Shape& shape, std::span<const Vec3> points, const Frame& frame) {
  Fit f;
  f.up = frame.up;
  f.forward = frame.forward;
  const Vec3 right = cross(frame.up, frame.forward);
  constexpr double kBig = std::numeric_limits<double>::max();
  double lo[3] = {kBig, kBig, kBig}, hi[3] = {-kBig, -kBig, -kBig};
  for (const Vec3& p : points) {
    const Vec3 d = sub(p, frame.origin);
    const double c[3] = {dot(d, right), dot(d, frame.up), dot(d, frame.forward)};
    for (int k = 0; k < 3; ++k) {
      lo[k] = c[k] < lo[k] ? c[k] : lo[k];
      hi[k] = c[k] > hi[k] ? c[k] : hi[k];
    }
  }
  if (points.empty()) {
    lo[0] = -0.5, lo[1] = 0, lo[2] = -0.5;
    hi[0] = 0.5, hi[1] = 1, hi[2] = 0.5;
  }
  f.height = hi[1] - lo[1] > 0 ? hi[1] - lo[1] : 1;
  for (int32_t j = 0; j < shape.joints; ++j) {
    const JointDef& d = shape.joint[j];
    Vec3 w = frame.origin;
    w = mad(w, right, lo[0] + (d.x + 0.5) * (hi[0] - lo[0]));
    w = mad(w, frame.up, lo[1] + d.y * (hi[1] - lo[1]));
    w = mad(w, frame.forward, lo[2] + (d.z + 0.5) * (hi[2] - lo[2]));
    f.joint[j] = w;
  }
  // Two passes: each joint halfway to the middle of the points nearest it.
  for (int pass = 0; pass < 2; ++pass) {
    std::array<Vec3, kMaxJoints> sum{};
    std::array<int32_t, kMaxJoints> n{};
    for (const Vec3& p : points) {
      int32_t best = 0;
      double best_d = kBig;
      for (int32_t j = 0; j < shape.joints; ++j) {
        const Vec3 d = sub(p, f.joint[j]);
        const double dd = dot(d, d);
        if (dd < best_d) best_d = dd, best = j;
      }
      sum[best] = add(sum[best], p);
      ++n[best];
    }
    for (int32_t j = 0; j < shape.joints; ++j)
      if (n[j] > 0) f.joint[j] = mul(add(f.joint[j], mul(sum[j], 1.0 / n[j])), 0.5);
  }
  // Capsule passes: every point goes to the bone it lies nearest as a share of that bone's
  // capsule radius (a chest's flank is nearer the thin arm hanging beside it than the spine's axis,
  // but far less deep in it), each bone is moved across its axis onto the middle of its points (its
  // joints by the moves of every bone at them) and takes their mean distance as its radius. The
  // first pass's radii come from the bones' masses: a bone's girth by the root of its
  // share of the heaviest's, the heaviest a tenth of the height.
  double heaviest = 0;
  for (int32_t b = 0; b < shape.bones; ++b)
    heaviest = shape.bone[b].mass > heaviest ? shape.bone[b].mass : heaviest;
  for (int32_t b = 0; b < shape.bones; ++b)
    f.capsule[b] =
        heaviest > 0 ? 0.1 * f.height * std::sqrt(shape.bone[b].mass / heaviest) : 0.05 * f.height;
  const double thin = 0.02 * f.height, thick = 0.3 * f.height;
  std::array<int32_t, kMaxJoints> degree{};  // the bones meeting at each joint
  for (int32_t b = 0; b < shape.bones; ++b) ++degree[shape.bone[b].a], ++degree[shape.bone[b].b];
  for (int32_t pass = 0; pass < kCapsulePasses; ++pass) {
    std::array<Vec3, kMaxBones> mid{};
    std::array<double, kMaxBones> sum{}, far{};
    std::array<int32_t, kMaxBones> n{};
    for (const Vec3& p : points) {
      const int32_t best = nearest_capsule(shape, f, p);
      mid[best] = add(mid[best], p);
      const Vec3 a = f.joint[shape.bone[best].a], e = f.joint[shape.bone[best].b];
      const double d = segment_distance(p, a, e);
      sum[best] += d;
      // The reach counts the points alongside the bone and past a free end (a sole, a fist), not
      // those round a joint it shares, which the next bone's ball holds.
      const Vec3 ae = sub(e, a);
      const double l2 = dot(ae, ae);
      const double t = l2 > 0 ? dot(sub(p, a), ae) / l2 : 0.5;
      const bool past_shared =
          (t < 0 && degree[shape.bone[best].a] > 1) || (t > 1 && degree[shape.bone[best].b] > 1);
      if (!past_shared) far[best] = d > far[best] ? d : far[best];
      ++n[best];
    }
    const bool last = pass + 1 == kCapsulePasses;
    std::array<Vec3, kMaxJoints> shift{};
    std::array<int32_t, kMaxJoints> weight{};
    for (int32_t b = 0; b < shape.bones; ++b) {
      double t = n[b] > 0 ? sum[b] / n[b] : 0.05 * f.height;
      f.capsule[b] = t < thin ? thin : t > thick ? thick : t;
      f.reach[b] = far[b];
      if (n[b] == 0 || last) continue;
      // The middle of its points, less its part along the axis: the move across it.
      const Vec3 a = f.joint[shape.bone[b].a], e = f.joint[shape.bone[b].b];
      const Vec3 c = mul(mid[b], 1.0 / n[b]);
      const Vec3 ae = sub(e, a);
      const double l2 = dot(ae, ae);
      const Vec3 off = sub(c, mad(a, ae, l2 > 0 ? dot(sub(c, a), ae) / l2 : 0));
      for (const uint8_t j : {shape.bone[b].a, shape.bone[b].b}) {
        shift[j] = mad(shift[j], off, n[b]);
        weight[j] += n[b];
      }
    }
    if (last) break;
    for (int32_t j = 0; j < shape.joints; ++j)
      if (weight[j] > 0) f.joint[j] = mad(f.joint[j], shift[j], 1.0 / weight[j]);
  }
  // Each bone's thickness, its girth in the body (its fins and contacts): the mean distance from
  // its axis of the points nearest it, so a short bone buried in the trunk keeps the trunk's girth.
  std::array<double, kMaxBones> sum{};
  std::array<int32_t, kMaxBones> n{};
  for (const Vec3& p : points) {
    int32_t best = 0;
    double best_d = kBig;
    for (int32_t b = 0; b < shape.bones; ++b) {
      const double d = segment_distance(p, f.joint[shape.bone[b].a], f.joint[shape.bone[b].b]);
      if (d < best_d) best_d = d, best = b;
    }
    sum[best] += best_d;
    ++n[best];
  }
  for (int32_t b = 0; b < shape.bones; ++b) {
    const double t = n[b] > 0 ? sum[b] / n[b] : 0.05 * f.height;
    f.thickness[b] = t < thin ? thin : t > thick ? thick : t;
    // Its reach: the farthest of its capsule's points, so the ball at a free end holds the skin
    // there (a sole's rim) out of the floor; at most a little past its girth, so a gun held in a
    // hand does not swell the hand and a limb's end does not grow into a wheel the body rolls on.
    const double cap = kReachOverGirth * f.thickness[b];
    f.reach[b] = f.reach[b] < cap ? f.reach[b] : cap;
  }
  return f;
}

}  // namespace ge::ragdoll
