// The limp body's build (points, bones and their shapes, joint ranges, hinges and tone from a
// fitted shape) and its step: one sweep per point into the world for the step's contact planes,
// then small Verlet steps, each solving the links, putting every bone back in its shape and the
// points on their side of the planes, and damping the tissue while the body touches; a second
// sweep so no solve pushes a point through a wall, then the contacts' friction; and the blow
// shared out over the bone it lands on and the whole body.
//
// ge:summary The limp body's build from a fit, its substepped Verlet step with contacts, the blow
// ge:keywords ragdoll make_body step_body strike verlet links contacts friction tone sleep
// ge:keywords substeps shape-matching polar-decomposition rotation-extraction tissue-damping
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#include "ragdoll/body.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/libm/libm.hpp"
#include "core/quat.hpp"
#include "detail/vec.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

// A blow moves the whole body by `kWholeShare` of its impulse, and the bone it lands on by up to
// `kLocalGain` more at the point nearest the hit: the limb that is hit jerks, the body follows
// through the joints. As changes of speed, not of momentum, so a light limb is never flung off.
constexpr double kWholeShare = 0.6;
constexpr double kLocalGain = 1.2;
// A fin sits this share of its bone's thickness off the axis, with this share as its radius, so
// its surface is the bone's.
constexpr double kFinOffset = 0.6;
constexpr double kFinRadius = 0.4;
// A hinge's bound is eased this far past straight, so a limb dead straight is not held against it.
constexpr double kHingeSlack = 0.02;
// A fold's far end may lean this share of its length (about 3 degrees) past straight the wrong way.
constexpr double kFoldSlack = 0.05;
// Passes over the links and bones after the second sweep has stopped a point.
constexpr int32_t kSettlePasses = 4;
// A bone's mass: this share on each end, the rest split between its two fins. A sixth on each end
// gives the bone a solid rod's swing about its middle (m L^2 / 12).
constexpr double kEndShare = 1.0 / 6;
// A point keeps last step's contact plane while it lies within this share of its radius (and two
// steps' fall) of it.
constexpr double kLieOn = 0.1;
// Turns of the rotation search a bone gets each pass; it starts from the last pass's turn, so one
// or two are nearly always enough.
constexpr int32_t kTurnSteps = 3;
// A bone's skin balls' mass together, a share of the bone's, taken from its fins, which sit as far
// off the axis: heavy enough that a ball pressed by the floor moves its bone (at a fiftieth, the
// bone's shape matching put each ball back in nearly whole, and the skin round the joints of the
// made-up figure stretched 1.73 -> 1.87x), and the bone still swings as before.
constexpr double kProbeShare = 0.25;

// A bone's points in its shape's order (ends, fins, skin balls); how many.
int32_t points_of(const BonePoints& bp, uint8_t q[kBonePoints]) {
  q[0] = bp.a, q[1] = bp.b, q[2] = bp.front, q[3] = bp.side;
  for (int32_t k = 0; k < bp.probes; ++k) q[4 + k] = bp.probe[k];
  return 4 + bp.probes;
}

// What a step's solves read every pass and no pass changes: each point's mass and each bone's.
struct Masses {
  std::array<double, kMaxPoints> point;
  std::array<double, kMaxBones> bone;
};

Masses masses_of(const Body& b) {
  Masses m;
  for (int32_t i = 0; i < b.points; ++i) m.point[i] = 1 / b.inv_mass[i];
  for (int32_t i = 0; i < b.bones; ++i) {
    uint8_t q[kBonePoints];
    const int32_t n = points_of(b.bone[i], q);
    double total = 0;
    for (int32_t k = 0; k < n; ++k) total += m.point[q[k]];
    m.bone[i] = total;
  }
  return m;
}

void add_link(Body& b, int32_t p, int32_t q, LinkKind kind, double lo, double hi) {
  Link& l = b.link[b.links++];
  l.a = static_cast<uint8_t>(p);
  l.b = static_cast<uint8_t>(q);
  l.kind = kind;
  l.rest = length(sub(b.at[q], b.at[p]));
  l.lo = lo;
  l.hi = hi;
}

void add_rigid(Body& b, int32_t p, int32_t q) {
  const double d = length(sub(b.at[q], b.at[p]));
  add_link(b, p, q, kRigid, d, d);
}

// The distance between the far ends of two bones meeting at a joint, at an angle of `deg` there
// (180 straight), the bones `lp` and `lc` long.
double far_ends(double lp, double lc, double deg) {
  constexpr double kPi = 3.14159265358979323846;
  const double d2 = lp * lp + lc * lc - 2 * lp * lc * core::libm::cos(deg * kPi / 180);
  return d2 > 0 ? std::sqrt(d2) : 0;
}

void satisfy(Body& b, const Link& l, double stiffness) {
  Vec3& p = b.at[l.a];
  Vec3& q = b.at[l.b];
  const Vec3 d = sub(q, p);
  const double len = length(d);
  if (len <= 0) return;
  double target = l.rest;
  if (l.kind == kRange) {
    if (len >= l.lo && len <= l.hi) return;
    target = len < l.lo ? l.lo : l.hi;
  }
  const double wa = b.inv_mass[l.a], wb = b.inv_mass[l.b];
  const double w = wa + wb;
  if (w <= 0) return;
  const double k = stiffness * (len - target) / (len * w);
  p = mad(p, d, k * wa);
  q = mad(q, d, -k * wb);
}

// A fold's far end put back on its side of the parent's line, at most `kFoldSlack` of its length
// past it: the far end and the joint pushed apart across the line by their masses.
// The fold side of a hinge as its points lie now: off the parent's line, away from its front fin
// (unit; zero where the fin lies on the line).
Vec3 fold_side(const Body& b, const Fold& f) {
  const Vec3 j = b.at[f.joint];
  const Vec3 line = normalized(sub(j, b.at[f.root]));
  const Vec3 fin = sub(b.at[f.front], j);
  const Vec3 n = mad(fin, line, -dot(fin, line));
  const double nn = dot(n, n);
  return nn > 0 ? mul(n, -1 / std::sqrt(nn)) : Vec3{0, 0, 0};
}

void hold_fold(Body& b, const Fold& f) {
  const Vec3 j = b.at[f.joint];
  const Vec3 n = fold_side(b, f);
  if (n.x == 0 && n.y == 0 && n.z == 0) return;
  const Vec3 v = sub(b.at[f.far], j);
  const double lean = dot(v, n), bound = -kFoldSlack * length(v);
  if (lean >= bound) return;
  // The child turned about the joint: each of its points moved across the line by how far out
  // along it it lies; the joint pushed back by the same momentum.
  const double vv = dot(v, v);
  const uint8_t pts[3] = {f.far, f.child_front, f.child_side};
  double share[3], m_child = 0;
  for (int32_t i = 0; i < 3; ++i) {
    share[i] = dot(sub(b.at[pts[i]], j), v) / vv;
    const double w = b.inv_mass[pts[i]];
    if (w > 0) m_child += share[i] * share[i] / w;
  }
  const double wj = b.inv_mass[f.joint];
  const double mj = wj > 0 ? 1 / wj : 0;
  if (!(m_child > 0)) return;
  // The far end goes `gap` across; the joint `back` the other way, so momentum is kept.
  const double gap = bound - lean;
  const double moved = mj > 0 ? gap * mj / (mj + m_child) : gap;
  for (int32_t i = 0; i < 3; ++i) b.at[pts[i]] = mad(b.at[pts[i]], n, moved * share[i]);
  if (mj > 0) b.at[f.joint] = mad(b.at[f.joint], n, -(gap - moved));
}

// A twist held: where the child has turned about its length against its parent more than its
// bound, its fins turned back about its line through the joint. Its far end lies on that line, so
// only the fins move; they lose the speed they had past the bound.
bool hold_twist(Body& b, const Twist& t, const Masses& mass) {
  core::Quat r = core::multiply(
      core::Quat{-b.turn[t.parent].x, -b.turn[t.parent].y, -b.turn[t.parent].z, b.turn[t.parent].w},
      b.turn[t.child]);
  if (r.w < 0) r = {-r.x, -r.y, -r.z, -r.w};
  const double along = r.x * t.axis.x + r.y * t.axis.y + r.z * t.axis.z;
  // An arctangent is never more than its tangent, so most joints are known to be inside their
  // bound without one (the last 1e-9 of it left to the exact test).
  if (2 * (along < 0 ? -along : along) < t.most_rad * (1 - 1e-9) * r.w) return false;
  const double tw = 2 * core::libm::atan2(along, r.w);
  if (tw <= t.most_rad && tw >= -t.most_rad) return false;
  const double back = tw > 0 ? t.most_rad - tw : -t.most_rad - tw;
  const BonePoints& c = b.bone[t.child];
  const Vec3 axis = normalized(sub(b.at[c.b], b.at[c.a]));
  const core::Quat q = core::from_axis_angle(axis.x, axis.y, axis.z, back);
  // The bone turned whole about its line: its turn, and its points placed from its shape round
  // its centre carried the same way, so the next measure reads the bound exactly.
  uint8_t pts[kBonePoints];
  const int32_t np = points_of(c, pts);
  Vec3 centre{0, 0, 0};
  for (int32_t k = 0; k < np; ++k) centre = mad(centre, b.at[pts[k]], mass.point[pts[k]]);
  centre = add(b.at[c.a], core::rotate(q, sub(mul(centre, 1 / mass.bone[t.child]), b.at[c.a])));
  core::Quat turn = core::multiply(q, b.turn[t.child]);
  core::normalize(turn);
  b.turn[t.child] = turn;
  for (int32_t k = 0; k < np; ++k)
    b.at[pts[k]] = add(centre, core::rotate(turn, b.shape[t.child][k]));
  return true;
}

// The three columns of `q` as a matrix.
void columns(const core::Quat& q, Vec3 c[3]) {
  // `core::rotate` of each axis with the products by 0 and 1 left out: the same bits.
  const double xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
  const double xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
  const double wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
  c[0] = {1 + 2 * (-yy - zz), 2 * (wz + xy), 2 * (xz - wy)};
  c[1] = {2 * (xy - wz), 1 + 2 * (-zz - xx), 2 * (wx + yz)};
  c[2] = {2 * (wy + xz), 2 * (yz - wx), 1 + 2 * (-xx - yy)};
}

// Bone `i`'s four points put back in its shape: the rigid placement nearest where they are, by
// mass. The turn is found by rotating the last one until its columns line up with the points'
// spread (the moment of the spread about each column), a few small turns from where it was.
void match_bone(Body& b, int32_t i, const Masses& mass) {
  uint8_t q[kBonePoints];
  const int32_t n = points_of(b.bone[i], q);
  Vec3 c{0, 0, 0};
  for (int32_t k = 0; k < n; ++k) c = mad(c, b.at[q[k]], mass.point[q[k]]);
  c = mul(c, 1 / mass.bone[i]);
  // The spread: a[j] = sum of m (p - c) r_j, the matrix's columns.
  Vec3 a[3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
  for (int32_t k = 0; k < n; ++k) {
    const Vec3 d = mul(sub(b.at[q[k]], c), mass.point[q[k]]);
    const Vec3& r = b.shape[i][k];
    a[0] = mad(a[0], d, r.x);
    a[1] = mad(a[1], d, r.y);
    a[2] = mad(a[2], d, r.z);
  }
  core::Quat turn = b.turn[i];
  for (int32_t it = 0; it < kTurnSteps; ++it) {
    Vec3 r[3];
    columns(turn, r);
    const Vec3 w = add(add(cross(r[0], a[0]), cross(r[1], a[1])), cross(r[2], a[2]));
    const double along = dot(r[0], a[0]) + dot(r[1], a[1]) + dot(r[2], a[2]);
    const double scale = 1 / ((along < 0 ? -along : along) + 1e-12);
    // The turn as a quaternion by its half tangent: no sine or cosine, and within the angle cubed
    // over 12 of the turn itself.
    const Vec3 half = mul(w, 0.5 * scale);
    const core::Quat d = core::multiply(core::Quat{half.x, half.y, half.z, 1}, turn);
    const double unit = 1 / std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z + d.w * d.w);
    turn = {d.x * unit, d.y * unit, d.z * unit, d.w * unit};
  }
  b.turn[i] = turn;
  for (int32_t k = 0; k < n; ++k) b.at[q[k]] = add(c, core::rotate(turn, b.shape[i][k]));
}

// The weights that make `p` out of bone `i`'s ends and fins as they lie now (the four are never in
// one plane: the fins stand off the axis at right angles); false for a flat bone.
bool shares_of(const Body& b, int32_t i, const Vec3& p, std::array<double, 4>& w) {
  const BonePoints& bp = b.bone[i];
  const Vec3 o = b.at[bp.a];
  const Vec3 e1 = sub(b.at[bp.b], o), e2 = sub(b.at[bp.front], o), e3 = sub(b.at[bp.side], o);
  const Vec3 r = sub(p, o);
  const Vec3 c23 = cross(e2, e3);
  const double vol = dot(e1, c23);
  if (!(vol > 1e-300 || vol < -1e-300)) return false;
  w[1] = dot(r, c23) / vol;
  w[2] = dot(e1, cross(r, e3)) / vol;
  w[3] = dot(e1, cross(e2, r)) / vol;
  w[0] = 1 - w[1] - w[2] - w[3];
  return true;
}

// A tie put right: where its two points (each a weighting of its bone's four) lie further apart
// than `hi` or nearer than `lo`, the eight points moved along the line between them by their
// weights and masses, so the two points meet the bound and each bone moves as a rigid body.
void hold_tie(Body& b, const TieLink& t) {
  const BonePoints& ba = b.bone[t.bone_a];
  const BonePoints& bb = b.bone[t.bone_b];
  const uint8_t qa[4] = {ba.a, ba.b, ba.front, ba.side}, qb[4] = {bb.a, bb.b, bb.front, bb.side};
  Vec3 pa{0, 0, 0}, pb{0, 0, 0};
  for (int32_t k = 0; k < 4; ++k) {
    pa = mad(pa, b.at[qa[k]], t.share_a[k]);
    pb = mad(pb, b.at[qb[k]], t.share_b[k]);
  }
  const Vec3 d = sub(pb, pa);
  const double len = length(d);
  if (!(len > 0)) return;
  const double gap = len > t.hi ? len - t.hi : len < t.lo ? len - t.lo : 0;
  if (gap == 0) return;
  const Vec3 n = mul(d, 1 / len);
  double sum = 0;
  for (int32_t k = 0; k < 4; ++k)
    sum += b.inv_mass[qa[k]] * t.share_a[k] * t.share_a[k] +
           b.inv_mass[qb[k]] * t.share_b[k] * t.share_b[k];
  if (!(sum > 0)) return;
  const double lambda = gap / sum;
  for (int32_t k = 0; k < 4; ++k) {
    b.at[qa[k]] = mad(b.at[qa[k]], n, lambda * b.inv_mass[qa[k]] * t.share_a[k]);
    b.at[qb[k]] = mad(b.at[qb[k]], n, -lambda * b.inv_mass[qb[k]] * t.share_b[k]);
  }
}

// `passes` over every link (tone links at `tone`), every point held on the far side of its contact
// plane, and every bone (`mass` its masses). How far each point was put back out of its plane adds
// to `pressed`.
void solve(Body& b, const Masses& mass, int32_t passes, double tone,
           std::array<double, kMaxPoints>* pressed) {
  for (int32_t it = 0; it < passes; ++it) {
    for (int32_t k = 0; k < b.links; ++k) {
      const Link& l = b.link[k];
      if (l.kind == kTone) {
        if (tone > 0) satisfy(b, l, tone);
      } else {
        satisfy(b, l, 1);
      }
    }
    for (int32_t k = 0; k < b.folds; ++k) hold_fold(b, b.fold[k]);
    for (int32_t k = 0; k < b.ties; ++k) hold_tie(b, b.tie[k]);
    for (int32_t i = 0; i < b.points; ++i) {
      const Vec3& n = b.touch_n[i];
      if (n.x == 0 && n.y == 0 && n.z == 0) continue;
      const double into = dot(sub(b.at[i], b.touch_at[i]), n);
      if (into >= 0) continue;
      b.at[i] = mad(b.at[i], n, -into);
      if (pressed) (*pressed)[i] -= into;
      // Where it was already inside (a body made with its feet in the floor), it is put out
      // without being thrown: that much of the push moves where it was too, so it is no speed.
      const double was = dot(sub(b.last[i], b.touch_at[i]), n);
      if (was < 0) b.last[i] = mad(b.last[i], n, -(was > into ? was : into));
    }
    for (int32_t i = 0; i < b.bones; ++i) match_bone(b, i, mass);
    // Twists from the turns just found.
    for (int32_t k = 0; k < b.twists; ++k) hold_twist(b, b.twist[k], mass);
  }
}

// The spin `omega` that gives angular momentum `spin` to a body whose inertia (symmetric) has the
// rows `ix`, `iy`, `iz`: each axis of the answer is the momentum's part across the plane the other
// two rows span, over the volume the three rows span. Zero for a body with no spread.
Vec3 spin_of(const Vec3& ix, const Vec3& iy, const Vec3& iz, const Vec3& spin) {
  const Vec3 yz = cross(iy, iz), zx = cross(iz, ix), xy = cross(ix, iy);
  const double volume = dot(ix, yz);
  if (!(volume > 1e-300 || volume < -1e-300)) return {0, 0, 0};
  return mul(Vec3{dot(yz, spin), dot(zx, spin), dot(xy, spin)}, 1 / volume);
}

// The tissue: every point's way this small step (where it is less where it was) eased toward the
// way it would have as part of the body moving rigidly (along with its centre, turning about it at
// the rate its spin and its spread give), keeping `keep` of the difference.
void damp_tissue(Body& b, double keep) {
  double total = 0;
  Vec3 c{0, 0, 0}, v{0, 0, 0};
  for (int32_t i = 0; i < b.points; ++i) {
    const double m = 1 / b.inv_mass[i];
    total += m;
    c = mad(c, b.at[i], m);
    v = mad(v, sub(b.at[i], b.last[i]), m);
  }
  c = mul(c, 1 / total);
  v = mul(v, 1 / total);
  Vec3 spin{0, 0, 0};
  // The inertia about the centre, row by row: sum of m (|r|^2 - r r^T).
  Vec3 ix{0, 0, 0}, iy{0, 0, 0}, iz{0, 0, 0};
  for (int32_t i = 0; i < b.points; ++i) {
    const double m = 1 / b.inv_mass[i];
    const Vec3 r = sub(b.at[i], c);
    spin = mad(spin, cross(r, sub(b.at[i], b.last[i])), m);
    const double rr = dot(r, r);
    ix = add(ix, mul(Vec3{rr - r.x * r.x, -r.x * r.y, -r.x * r.z}, m));
    iy = add(iy, mul(Vec3{-r.y * r.x, rr - r.y * r.y, -r.y * r.z}, m));
    iz = add(iz, mul(Vec3{-r.z * r.x, -r.z * r.y, rr - r.z * r.z}, m));
  }
  const Vec3 omega = spin_of(ix, iy, iz, spin);
  for (int32_t i = 0; i < b.points; ++i) {
    const Vec3 r = sub(b.at[i], c);
    const Vec3 rigid = add(v, cross(omega, r));
    const Vec3 way = sub(b.at[i], b.last[i]);
    const Vec3 eased = mad(rigid, sub(way, rigid), keep);
    b.last[i] = sub(b.at[i], eased);
  }
}

}  // namespace

Body make_body(const Shape& shape, const Fit& pose, const Vec3& velocity, const Settings& s) {
  Body b;
  b.s = s;
  b.height = pose.height;
  if (b.s.sleep_speed <= 0) b.s.sleep_speed = 0.01 * pose.height;
  if (b.s.push_out_speed <= 0) b.s.push_out_speed = 0.25 * pose.height;
  std::array<double, kMaxPoints> mass{};
  for (int32_t j = 0; j < shape.joints; ++j) {
    b.at[j] = pose.joint[j];
    b.radius[j] = 0;
  }
  b.points = shape.joints;
  double total = 0;
  for (int32_t i = 0; i < shape.bones; ++i) total += shape.bone[i].mass;
  const std::array<double, kMaxJoints> ball = joint_radii(shape, pose);
  for (int32_t j = 0; j < shape.joints; ++j) b.radius[j] = ball[j];
  for (int32_t i = 0; i < shape.bones; ++i) {
    const BoneDef& d = shape.bone[i];
    const double th = pose.thickness[i];
    b.capsule[i] = pose.capsule[i] > 0 ? pose.capsule[i] : th;
    const Vec3 a = b.at[d.a], e = b.at[d.b];
    const Vec3 axis = normalized(sub(e, a));
    // The front: the fit's own for this bone, or the body's forward off the axis; for a bone lying
    // along it, the body's up.
    const Vec3& own = pose.front[i];
    const bool has_own = own.x != 0 || own.y != 0 || own.z != 0;
    const Vec3 ahead = has_own ? own : pose.forward;
    Vec3 front = mad(ahead, axis, -dot(ahead, axis));
    if (dot(front, front) < 0.09) front = mad(pose.up, axis, -dot(pose.up, axis));
    front = normalized(front);
    const Vec3 side = cross(axis, front);
    const Vec3 mid = mul(add(a, e), 0.5);
    BonePoints& bp = b.bone[i];
    bp.a = d.a;
    bp.b = d.b;
    bp.front = static_cast<uint8_t>(b.points++);
    bp.side = static_cast<uint8_t>(b.points++);
    b.at[bp.front] = mad(mid, front, kFinOffset * th);
    b.at[bp.side] = mad(mid, side, kFinOffset * th);
    b.radius[bp.front] = b.radius[bp.side] = kFinRadius * th;
    // Its skin balls, while the body has points for them.
    const int32_t probes = pose.probes[i] < kMaxProbes ? pose.probes[i] : kMaxProbes;
    for (int32_t k = 0; k < probes && b.points < kMaxPoints; ++k) {
      bp.probe[bp.probes++] = static_cast<uint8_t>(b.points);
      b.at[b.points] = pose.probe[i][k].at;
      b.radius[b.points] = pose.probe[i][k].radius;
      ++b.points;
    }
    const double m = shape.bone[i].mass / total;
    const double each = bp.probes > 0 ? kProbeShare / bp.probes : 0;
    const double fin = 0.5 - kEndShare - 0.5 * each * bp.probes;
    mass[bp.a] += kEndShare * m;
    mass[bp.b] += kEndShare * m;
    mass[bp.front] += fin * m;
    mass[bp.side] += fin * m;
    for (int32_t k = 0; k < bp.probes; ++k) mass[bp.probe[k]] += each * m;
  }
  b.bones = shape.bones;
  for (int32_t i = 0; i < b.points; ++i) b.inv_mass[i] = mass[i] > 0 ? 1 / mass[i] : 0;
  // Every bone's shape about its centre by mass (the masses the points have in the whole body,
  // which is what the bone's placement weighs them by), unturned.
  for (int32_t i = 0; i < b.bones; ++i) {
    uint8_t q[kBonePoints];
    const int32_t n = points_of(b.bone[i], q);
    Vec3 c{0, 0, 0};
    double m = 0;
    for (int32_t k = 0; k < n; ++k) c = mad(c, b.at[q[k]], mass[q[k]]), m += mass[q[k]];
    c = mul(c, 1 / m);
    for (int32_t k = 0; k < n; ++k) b.shape[i][k] = sub(b.at[q[k]], c);
    b.turn[i] = core::identity();
  }
  // Ties: two skin points held within the range the animation keeps them, widened to take in
  // the pose the body died in.
  for (int32_t k = 0; k < pose.ties && b.ties < kMaxTies; ++k) {
    const Tie& t = pose.tie[k];
    TieLink& l = b.tie[b.ties];
    if (!shares_of(b, t.bone_a, t.at_a, l.share_a) || !shares_of(b, t.bone_b, t.at_b, l.share_b))
      continue;
    l.bone_a = t.bone_a;
    l.bone_b = t.bone_b;
    const double now = length(sub(t.at_b, t.at_a));
    l.lo = now < t.lo ? now : t.lo;
    l.hi = now > t.hi ? now : t.hi;
    ++b.ties;
  }
  for (int32_t i = 0; i < shape.limits; ++i) {
    const LimitDef& d = shape.limit[i];
    const BonePoints& p = b.bone[d.parent];
    const BonePoints& c = b.bone[d.child];
    // The joint they share, and each one's far end.
    const int32_t j = (p.a == c.a || p.a == c.b) ? p.a : p.b;
    const int32_t pf = j == p.a ? p.b : p.a;
    const int32_t cf = j == c.a ? c.b : c.a;
    if (d.min_deg < 0) {
      add_rigid(b, pf, cf);
      add_rigid(b, p.front, cf);
      add_rigid(b, p.side, cf);
      continue;
    }
    const double lp = length(sub(b.at[pf], b.at[j]));
    const double lc = length(sub(b.at[cf], b.at[j]));
    const double now = length(sub(b.at[cf], b.at[pf]));
    double lo = far_ends(lp, lc, d.min_deg), hi = far_ends(lp, lc, d.max_deg);
    lo = now < lo ? now : lo;
    hi = now > hi ? now : hi;
    add_link(b, pf, cf, kRange, lo, hi);
    add_link(b, pf, cf, kTone, 0, 0);
    add_link(b, p.front, cf, kTone, 0, 0);
    if (d.lean_deg > 0) {
      // The child's far end kept between where it would be leaning `lean_deg` toward the
      // parent's side fin and as far away from it: its distance to the fin, both ways round.
      const Vec3 along = normalized(sub(b.at[cf], b.at[j]));
      const Vec3 off = sub(b.at[p.side], b.at[j]);
      const Vec3 across = normalized(mad(off, along, -dot(off, along)));
      const double rad = d.lean_deg * core::kPi / 180;
      const double co = core::libm::cos(rad), sn = core::libm::sin(rad);
      const double toward =
          length(sub(mad(mad(b.at[j], along, lc * co), across, lc * sn), b.at[p.side]));
      const double away =
          length(sub(mad(mad(b.at[j], along, lc * co), across, -lc * sn), b.at[p.side]));
      const double now_side = length(sub(b.at[cf], b.at[p.side]));
      const double lo_side = std::min({toward, away, now_side}),
                   hi_side = std::max({toward, away, now_side});
      add_link(b, p.side, cf, kRange, lo_side, hi_side);
    }
    if (d.twist_deg > 0)
      b.twist[b.twists++] = {d.parent, d.child, normalized(sub(b.at[cf], b.at[j])),
                             d.twist_deg * 3.14159265358979323846 / 180};
    if (d.hinge != 0 && (d.fold.x != 0 || d.fold.y != 0 || d.fold.z != 0)) {
      // A body that died folded against the side its animation showed (frames the derivation
      // did not read, a pose between two frames) keeps the joint free: held, the limb would be
      // thrown across at once and the skin round it torn (Quake II's gunner: 1.5x to 3.1x).
      const Fold f{static_cast<uint8_t>(pf),
                   static_cast<uint8_t>(j),
                   static_cast<uint8_t>(cf),
                   p.front,
                   c.front,
                   c.side};
      const Vec3 v = sub(b.at[cf], b.at[j]);
      if (dot(v, fold_side(b, f)) >= -kFoldSlack * length(v)) b.fold[b.folds++] = f;
    } else if (d.hinge != 0) {
      // Where the child's far end would be with the limb straight, and the front fin's distance
      // to it: a knee keeps its far end at least that far from the front, an elbow at most.
      const Vec3 straight = mad(b.at[j], normalized(sub(b.at[j], b.at[pf])), lc);
      const double h = length(sub(straight, b.at[p.front]));
      const double fin_now = length(sub(b.at[cf], b.at[p.front]));
      if (d.hinge > 0) {
        const double bound = h * (1 - kHingeSlack);
        add_link(b, p.front, cf, kRange, fin_now < bound ? fin_now : bound, 1e300);
      } else {
        const double bound = h * (1 + kHingeSlack);
        add_link(b, p.front, cf, kRange, 0, fin_now > bound ? fin_now : bound);
      }
    }
  }
  for (int32_t i = 0; i < b.points; ++i) b.last[i] = mad(b.at[i], velocity, -s.dt_s);
  return b;
}

void step_body(Body& b, const World& world) {
  if (b.asleep) return;
  const Settings& s = b.s;
  const double dt = s.dt_s;
  const int32_t subs = s.substeps > 0 ? s.substeps : 1;
  const double h = dt / subs;
  const double keep = 1 - s.drag_per_s * dt > 0 ? 1 - s.drag_per_s * dt : 0;
  const Vec3 fall = mul(s.gravity, h * h);
  double slack = s.slack_s > 0 ? 1 - b.t_s / s.slack_s : 0;
  slack = slack < 0 ? 0 : slack;
  const double tone = s.tone * slack;
  const double tissue = 1 - s.tissue_per_s * h > 0 ? 1 - s.tissue_per_s * h : 0;
  // The step's contact planes: each point swept from where it is to where the whole step would
  // take it. Its way is then cut to a small step's.
  std::array<Vec3, kMaxPoints> start;
  std::array<bool, kMaxPoints> began_inside{};
  bool touching = false;
  const double reach = 2 * length(s.gravity) * dt * dt;
  for (int32_t i = 0; i < b.points; ++i) {
    const Vec3 v = mul(sub(b.at[i], b.last[i]), keep);
    start[i] = b.at[i];
    b.last[i] = mad(b.at[i], v, -1.0 / subs);
    // Last step's plane, kept while the point still lies on it: a point at rest moves too little
    // for its sweep to meet the surface it lies on, and without the plane the small steps would
    // let it sag in for the second sweep to put back, every step, as if it were moving.
    const Vec3 was_n = b.touch_n[i];
    const bool lay = (was_n.x != 0 || was_n.y != 0 || was_n.z != 0) &&
                     dot(sub(b.at[i], b.touch_at[i]), was_n) < kLieOn * b.radius[i] + reach;
    b.touch_n[i] = {0, 0, 0};
    if (!world.sweep) continue;
    const Contact c = world.sweep(world.ctx, start[i],
                                  add(add(b.at[i], v), mul(s.gravity, dt * dt)), b.radius[i]);
    if (c.hit) {
      b.touch_at[i] = c.at;
      b.touch_n[i] = c.normal;
    } else if (lay) {
      b.touch_n[i] = was_n;
    } else {
      continue;
    }
    // A point that starts the step inside its surface (a body made with its feet in the floor) is
    // put out at no more than `Settings::push_out_speed`: the plane is held that far in, so the
    // push neither throws the point nor, through its bone, the body.
    const double inside = -dot(sub(start[i], b.touch_at[i]), b.touch_n[i]);
    const double out = s.push_out_speed * dt;
    if (inside > out) {
      b.touch_at[i] = mad(b.touch_at[i], b.touch_n[i], out - inside);
      began_inside[i] = true;
    }
    touching = true;
  }
  const Masses mass = masses_of(b);
  for (int32_t k = 0; k < subs; ++k) {
    for (int32_t i = 0; i < b.points; ++i) {
      const Vec3 was = b.at[i];
      b.at[i] = add(add(b.at[i], sub(b.at[i], b.last[i])), fall);
      b.last[i] = was;
    }
    std::array<double, kMaxPoints> pressed{};
    solve(b, mass, s.passes, tone, &pressed);
    if (!touching) continue;
    // Dry friction: a point put back out of its plane this small step loses up to `grip` times
    // that depth (what its weight and its fall pressed it in by) of its way along the plane; all
    // of it when that is less, so a body at rest on a slope stays put. Its way, not its place: the
    // points stay where the rules put them.
    for (int32_t i = 0; i < b.points; ++i) {
      if (pressed[i] <= 0) continue;
      const Vec3& pn = b.touch_n[i];
      const Vec3 way = sub(b.at[i], b.last[i]);
      const Vec3 along = mad(way, pn, -dot(way, pn));
      const double slide = length(along);
      if (slide <= 0) continue;
      const double cut = s.grip * pressed[i];
      b.last[i] = mad(b.last[i], along, (cut < slide ? cut : slide) / slide);
    }
    damp_tissue(b, tissue);
  }
  // Back to a whole step's way: where it went from where it started. (The last small step's way
  // times their count is not it: a point the rules push about inside a step would keep a way it
  // never went, and press on as if moving while it stands still.)
  for (int32_t i = 0; i < b.points; ++i) b.last[i] = mad(b.at[i], sub(b.at[i], b.last[i]), -subs);
  // A second sweep from where each point started: a solve may have pushed one through a surface
  // no first sweep met. A point stopped here gets that surface as its plane, and a short solve
  // settles the links round it.
  bool met = false;
  for (int32_t i = 0; i < b.points; ++i) {
    if (!world.sweep) break;
    if (began_inside[i]) continue;  // held by its plane, put out slowly: a sweep would snap it
    const Contact c = world.sweep(world.ctx, start[i], b.at[i], b.radius[i]);
    if (!c.hit) continue;
    // Stopped: its way this step is what it really went, not what the small steps gave it, less
    // any push out of a surface it had started inside (that is no speed either).
    b.at[i] = c.at;
    const double inside = dot(sub(start[i], c.at), c.normal);
    b.last[i] = inside < 0 ? mad(start[i], c.normal, -inside) : start[i];
    const Vec3& n = b.touch_n[i];
    if (n.x == 0 && n.y == 0 && n.z == 0) b.touch_at[i] = c.at, b.touch_n[i] = c.normal;
    met = true;
  }
  if (met) solve(b, mass, kSettlePasses, tone, nullptr);
  double moving = 0, moved_mass = 0;
  for (int32_t i = 0; i < b.points; ++i) {
    Vec3 v = sub(b.at[i], b.last[i]);
    const Vec3& n = b.touch_n[i];
    if (n.x != 0 || n.y != 0 || n.z != 0) {
      const double vn = dot(v, n);
      if (vn < 0) v = mad(v, n, -vn);
      const double grip = 1 - s.friction_per_s * dt > 0 ? 1 - s.friction_per_s * dt : 0;
      const double vn2 = dot(v, n);
      v = mad(mul(v, grip), n, vn2 * (1 - grip));
      b.last[i] = sub(b.at[i], v);
    }
    // How far it really went this step (its way can hold a push the rules undo, at rest),
    // weighed by its mass.
    const Vec3 went = sub(b.at[i], start[i]);
    moving += dot(went, went) / b.inv_mass[i];
    moved_mass += mass.point[i];
  }
  b.t_s += dt;
  // Still: the body's mean square speed by mass (twice its kinetic energy a unit of mass) under
  // the sleep speed's square. A limb easing down at a fraction of it does not keep it awake.
  const double limit = s.sleep_speed * dt;
  b.still_s = moving < limit * limit * moved_mass ? b.still_s + dt : 0;
  if (b.still_s >= s.sleep_s) b.asleep = true;
}

void strike(Body& b, const Vec3& at, const Vec3& impulse) {
  b.asleep = false;
  b.still_s = 0;
  if (b.points == 0) return;
  // The bone the blow lands on: the one whose axis passes nearest.
  int32_t hit = 0;
  double best = 1e300;
  for (int32_t i = 0; i < b.bones; ++i) {
    const Vec3 a = b.at[b.bone[i].a], e = b.at[b.bone[i].b];
    const Vec3 ab = sub(e, a);
    const double l2 = dot(ab, ab);
    double t = l2 > 0 ? dot(sub(at, a), ab) / l2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    const Vec3 d = sub(at, mad(a, ab, t));
    const double dd = dot(d, d);
    if (dd < best) best = dd, hit = i;
  }
  const double dt = b.s.dt_s;
  // The whole body's share: the same change of speed at every point.
  const Vec3 all = mul(impulse, kWholeShare);
  for (int32_t i = 0; i < b.points; ++i) b.last[i] = mad(b.last[i], all, -dt);
  // The bone's: shared among its four points by nearness.
  const BonePoints& bp = b.bone[hit];
  const uint8_t q[4] = {bp.a, bp.b, bp.front, bp.side};
  double w[4], sum = 0;
  for (int32_t k = 0; k < 4; ++k) {
    w[k] = 1 / (length(sub(at, b.at[q[k]])) + 0.05 * b.height);
    sum += w[k];
  }
  for (int32_t k = 0; k < 4; ++k) {
    const double share = kLocalGain * w[k] / sum * 4 / 3;
    b.last[q[k]] = mad(b.last[q[k]], impulse, -share * dt);
  }
}

Vec3 centre_of(const Body& b) {
  Vec3 c{0, 0, 0};
  double m = 0;
  for (int32_t i = 0; i < b.points; ++i) {
    const double mi = b.inv_mass[i] > 0 ? 1 / b.inv_mass[i] : 0;
    c = mad(c, b.at[i], mi);
    m += mi;
  }
  return m > 0 ? mul(c, 1 / m) : c;
}

uint64_t body_hash(const Body& b, uint64_t h) {
  auto fold = [&h](double v) {
    uint64_t u;
    std::memcpy(&u, &v, sizeof u);
    for (int k = 0; k < 8; ++k) {
      h ^= (u >> (8 * k)) & 0xff;
      h *= 0x100000001b3ull;
    }
  };
  for (int32_t i = 0; i < b.points; ++i) {
    fold(b.at[i].x), fold(b.at[i].y), fold(b.at[i].z);
    fold(b.last[i].x), fold(b.last[i].y), fold(b.last[i].z);
  }
  return h;
}

std::array<double, kMaxJoints> joint_radii(const Shape& shape, const Fit& fit) {
  std::array<double, kMaxJoints> r{};
  std::array<int32_t, kMaxJoints> ends{};  // the bones meeting at each joint
  for (int32_t i = 0; i < shape.bones; ++i) ++ends[shape.bone[i].a], ++ends[shape.bone[i].b];
  for (int32_t i = 0; i < shape.bones; ++i) {
    const BoneDef& d = shape.bone[i];
    // The balls at its ends: its girth; at a limb's free end (a foot, a hand, the head), as far as
    // its skin reaches if that is farther, so a sole or a fist never lies through the floor. A ball
    // that big at a joint in the trunk would roll the body: those keep the girth, and the skin
    // that bulges past them takes skin balls (`add_probes`).
    const double th = fit.thickness[i];
    const double reach = fit.reach[i] > th ? fit.reach[i] : th;
    const double end_a = ends[d.a] == 1 ? reach : th, end_b = ends[d.b] == 1 ? reach : th;
    r[d.a] = end_a > r[d.a] ? end_a : r[d.a];
    r[d.b] = end_b > r[d.b] ? end_b : r[d.b];
  }
  return r;
}

void add_probes(const Shape& shape, Fit& fit, std::span<const Vec3> points,
                std::span<const uint8_t> bone_of, double tolerance) {
  const std::array<double, kMaxJoints> ball = joint_radii(shape, fit);
  const double tol = tolerance * fit.height;
  const size_t n = points.size() < bone_of.size() ? points.size() : bone_of.size();
  // The body's points before any skin ball: the joints and two fins a bone.
  int32_t room = kMaxPoints - shape.joints - 2 * shape.bones;
  for (int32_t i = 0; i < shape.bones; ++i) {
    fit.probes[i] = 0;
    const Vec3 a = fit.joint[shape.bone[i].a], e = fit.joint[shape.bone[i].b];
    const double ra = ball[shape.bone[i].a], rb = ball[shape.bone[i].b];
    const Vec3 ae = sub(e, a);
    const double l2 = dot(ae, ae);
    while (fit.probes[i] < kMaxProbes && room > 0) {
      // The skin point farthest outside the hull of the end balls and the balls so far.
      double worst = tol;
      Vec3 at{0, 0, 0}, out{0, 0, 0};
      double off = 0;
      for (size_t v = 0; v < n; ++v) {
        if (bone_of[v] != i) continue;
        const Vec3& p = points[v];
        double t = l2 > 0 ? dot(sub(p, a), ae) / l2 : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const Vec3 d = sub(p, mad(a, ae, t));
        const double dist = length(d);
        double past = dist - (ra + (rb - ra) * t);
        for (int32_t k = 0; k < fit.probes[i] && past > 0; ++k) {
          const double q = length(sub(p, fit.probe[i][k].at)) - fit.probe[i][k].radius;
          past = q < past ? q : past;
        }
        if (past > worst && dist > 0) worst = past, at = p, out = mul(d, 1 / dist), off = dist;
      }
      if (worst <= tol) break;
      // A ball half as wide as the bulge is far from the axis, touching the skin there.
      const double r = 0.5 * off;
      fit.probe[i][fit.probes[i]++] = {mad(at, out, -r), r};
      --room;
    }
  }
}

}  // namespace ge::ragdoll
