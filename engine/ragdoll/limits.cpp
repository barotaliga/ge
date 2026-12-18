// Joint limits' arithmetic: the least turn between two directions, the swing and twist a child's
// turn against its parent splits into, the built-in shapes' bone orientations at death down the
// tree, the body's limits recentred and widened to its pose at death, and the pass that holds them
// by turning the limb and the rest of the body against each other.
//
// ge:summary Ragdoll joint limits: swing-twist split, orientations at death, the holding pass
// ge:keywords ragdoll joint limit swing twist hold_limits orient_bones turn_between angles_of
// ge:skill assets
// ge:test tests/ragdoll_limits_test.cpp
#include "ragdoll/limits.hpp"

#include <cmath>

#include "core/libm/libm.hpp"
#include "detail/vec.hpp"
#include "ragdoll/body.hpp"

namespace ge::ragdoll {

namespace {

using core::Quat;
using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180;
// A bound is widened this much past the pose at death, so the pose is not held against it.
constexpr double kDeathSlack = 2 * kDeg;

Quat conj(const Quat& q) { return {-q.x, -q.y, -q.z, q.w}; }

// The swing of `rel` (where it points `axis`, against `centre`) as a vector across `centre`
// (radians), its parts along `bend` and `across`; and the twist left about `axis` once the least
// turn from `centre` (after the turn that carries `axis` onto `centre`) is taken off. The twist is
// read against the middle of the joint's range, never against a direction near the edge of it: read
// against the rest direction, a knee folded 150 degrees would have its twist swing wildly with every
// small move, as every swing-twist split does near half a turn.
struct Split {
  double x = 0, y = 0, twist = 0;
};

Split split(const Quat& rel, const Vec3& axis, const Vec3& centre, const Vec3& bend,
            const Vec3& across) {
  const Vec3 d = core::rotate(rel, axis);
  const Quat mid = turn_between(axis, centre, detail::any_perpendicular(axis));
  const Quat swing = core::multiply(turn_between(centre, d, detail::any_perpendicular(centre)), mid);
  const Quat t = core::multiply(conj(swing), rel);  // about `axis`
  Split s;
  s.twist = 2 * core::libm::atan2(t.x * axis.x + t.y * axis.y + t.z * axis.z, t.w);
  if (s.twist > kPi) s.twist -= 2 * kPi;
  if (s.twist < -kPi) s.twist += 2 * kPi;
  const Vec3 lean = mad(d, centre, -dot(d, centre));
  const double l = length(lean);
  double c = dot(d, centre);
  c = c < -1 ? -1 : c > 1 ? 1 : c;
  const double theta = core::libm::acos(c);
  if (l > 1e-12) {
    s.x = theta * dot(lean, bend) / l;
    s.y = theta * dot(lean, across) / l;
  } else if (theta > 1) {
    s.x = theta;  // straight back on itself: counted along `bend`
  }
  return s;
}

// The turn a split stands for: the swing (`x`, `y` across `centre`) after the turn from `axis` to
// `centre`, after the twist `tw` about `axis`.
Quat unsplit(const JointLimit& l, double x, double y, double tw) {
  const double theta = std::sqrt(x * x + y * y);
  Vec3 d = l.centre;
  if (theta > 1e-12) {
    const Vec3 lean = mad(mul(l.bend, x / theta), l.across, y / theta);
    d = mad(mul(l.centre, core::libm::cos(theta)), lean, core::libm::sin(theta));
  }
  const Quat mid = turn_between(l.axis, l.centre, detail::any_perpendicular(l.axis));
  const Quat swing =
      core::multiply(turn_between(l.centre, d, detail::any_perpendicular(l.centre)), mid);
  return core::multiply(swing, core::from_axis_angle(l.axis.x, l.axis.y, l.axis.z, tw));
}

// The half-axes of the quarter `x`, `y` lies in.
void quarter(const std::array<double, 4>& sw, double x, double y, double* a, double* b,
             int32_t* ia, int32_t* ib) {
  *ia = x >= 0 ? 0 : 1;
  *ib = y >= 0 ? 2 : 3;
  *a = sw[*ia];
  *b = sw[*ib];
}

// How far outside its quarter's ellipse a swing is: above 1 outside.
double outside(double x, double y, double a, double b) {
  a = a > 1e-9 ? a : 1e-9;
  b = b > 1e-9 ? b : 1e-9;
  return (x / a) * (x / a) + (y / b) * (y / b);
}

// The nearest point to (`x`, `y`) on the ellipse of half-axes `a`, `b` in its quarter, for a point
// outside it: a long narrow bound (a knee folds far one way and hardly sideways) is met by taking
// away the sideways part, not by pulling the whole swing in toward the centre. The point is
// (a^2 x / (t + a^2), b^2 y / (t + b^2)) for the t > 0 that puts it on the ellipse, found by
// halving.
void nearest_on_ellipse(double a, double b, double* x, double* y) {
  a = a > 1e-9 ? a : 1e-9;
  b = b > 1e-9 ? b : 1e-9;
  const double ax = a * *x, by = b * *y;
  const auto f = [&](double t) {
    const double u = ax / (t + a * a), v = by / (t + b * b);
    return u * u + v * v - 1;
  };
  double lo = 0, hi = std::fabs(ax) + std::fabs(by);
  for (int32_t i = 0; i < 60; ++i) {
    const double mid = 0.5 * (lo + hi);
    (f(mid) > 0 ? lo : hi) = mid;
  }
  const double t = 0.5 * (lo + hi);
  *x = a * a * *x / (t + a * a);
  *y = b * b * *y / (t + b * b);
}

// A bone's orientation now: its turn since death after its orientation at death.
Quat orientation(const Body& b, int32_t i) { return core::multiply(b.turn[i], b.orient[i]); }

// The angle of unit `q`'s turn, 0..pi, and its axis (unit; any when the angle is zero).
double angle_axis(Quat q, Vec3* axis) {
  if (q.w < 0) q = {-q.x, -q.y, -q.z, -q.w};
  const double s = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
  if (s < 1e-15) {
    *axis = {1, 0, 0};
    return 0;
  }
  *axis = {q.x / s, q.y / s, q.z / s};
  return 2 * core::libm::atan2(s, q.w);
}

// A joint put back by a turn of `angle` about unit `u`: the limb past it (bone `i` and every bone
// hung below it) and the rest of the body (the joint's own point with it) are two rigid pieces.
// Each turns about its own centre of mass, the limb one way and the rest the other, by the other's
// share of their inertia about `u`, then both slide, by mass, to meet at the joint again. That is
// a couple and a push at the joint: neither the body's momentum nor its spin changes, and the
// limb's swing past its stop goes into the body as a real joint's would.
//
// Of the turn, only what this step's own motion took past the bound (the two pieces' spins about
// `u`, the limb's against the rest's) is taken out of that motion: a stop that keeps no bounce. The
// rest of it, error the other passes left, moves where each point was with it, so it is no speed,
// and no pass puts energy in. Every bone's turn goes with its points, so no bone's turn is left
// behind them for the next joint's measure.
void turn_apart(Body& b, int32_t i, int32_t joint, const Vec3& u, double angle) {
  std::array<bool, kMaxBones> limb{};
  std::array<bool, kMaxPoints> in_limb{};
  for (int32_t k = 0; k < b.bones; ++k) {
    int32_t up = k;
    for (int32_t guard = 0; up >= 0 && up != i && guard < kMaxBones; ++guard) up = b.up[up];
    if (up != i) continue;
    limb[k] = true;
    const BonePoints& bp = b.bone[k];
    in_limb[bp.a] = in_limb[bp.b] = in_limb[bp.front] = in_limb[bp.side] = true;
  }
  in_limb[joint] = false;
  double m[2] = {0, 0};
  Vec3 c[2] = {{0, 0, 0}, {0, 0, 0}};
  for (int32_t p = 0; p < b.points; ++p) {
    const int32_t side = in_limb[p] ? 0 : 1;
    const double mp = b.inv_mass[p] > 0 ? 1 / b.inv_mass[p] : 0;
    m[side] += mp;
    c[side] = mad(c[side], b.at[p], mp);
  }
  if (!(m[0] > 0 && m[1] > 0)) return;
  c[0] = mul(c[0], 1 / m[0]);
  c[1] = mul(c[1], 1 / m[1]);
  double inertia[2] = {0, 0}, spin[2] = {0, 0};
  for (int32_t p = 0; p < b.points; ++p) {
    if (!(b.inv_mass[p] > 0)) continue;
    const int32_t side = in_limb[p] ? 0 : 1;
    const Vec3 arm = sub(b.at[p], c[side]);
    const Vec3 r = cross(arm, u);
    inertia[side] += dot(r, r) / b.inv_mass[p];
    spin[side] += dot(cross(arm, sub(b.at[p], b.last[p])), u) / b.inv_mass[p];
  }
  if (!(inertia[0] > 0 && inertia[1] > 0)) return;
  // How far this step's own motion turned the limb out against the rest, about `u`.
  const double out = spin[1] / inertia[1] - spin[0] / inertia[0];
  const double stop = out <= 0 ? 0 : out < angle ? out : angle;
  const double keep = 1 - stop / angle;
  const double total = inertia[0] + inertia[1];
  const double share[2] = {angle * inertia[1] / total, -angle * inertia[0] / total};
  const Quat q[2] = {core::from_axis_angle(u.x, u.y, u.z, share[0]),
                     core::from_axis_angle(u.x, u.y, u.z, share[1])};
  const Quat qk[2] = {core::from_axis_angle(u.x, u.y, u.z, keep * share[0]),
                      core::from_axis_angle(u.x, u.y, u.z, keep * share[1])};
  // Where each piece carries the joint, and where they meet.
  const Vec3 j0 = add(c[0], core::rotate(q[0], sub(b.at[joint], c[0])));
  const Vec3 j1 = add(c[1], core::rotate(q[1], sub(b.at[joint], c[1])));
  const Vec3 meet = mul(add(mul(j0, m[0]), mul(j1, m[1])), 1 / (m[0] + m[1]));
  const Vec3 slide[2] = {sub(meet, j0), sub(meet, j1)};
  for (int32_t p = 0; p < b.points; ++p) {
    const int32_t side = in_limb[p] ? 0 : 1;
    b.at[p] = add(add(c[side], core::rotate(q[side], sub(b.at[p], c[side]))), slide[side]);
    if (keep > 0)
      b.last[p] =
          add(add(c[side], core::rotate(qk[side], sub(b.last[p], c[side]))), mul(slide[side], keep));
  }
  for (int32_t k = 0; k < b.bones; ++k) {
    Quat t = core::multiply(q[limb[k] ? 0 : 1], b.turn[k]);
    b.turn[k] = core::normalize(t);
  }
}

}  // namespace

Quat turn_between(const Vec3& from, const Vec3& to, const Vec3& fallback) {
  const double c = dot(from, to);
  if (c < -1 + 1e-12) return {fallback.x, fallback.y, fallback.z, 0};
  const Vec3 x = cross(from, to);
  Quat q{x.x, x.y, x.z, 1 + c};
  return core::normalize(q);
}

JointAngles angles_of(const Quat& rel, const Vec3& axis, const Vec3& centre, const Vec3& bend,
                      const Vec3& across) {
  const Split s = split(rel, axis, centre, bend, across);
  JointAngles a;
  a.bend = s.x / kDeg;
  a.across = s.y / kDeg;
  a.swing = std::sqrt(s.x * s.x + s.y * s.y) / kDeg;
  a.twist = s.twist / kDeg;
  return a;
}

std::array<Quat, kMaxBones> orient_bones(const Shape& shape, const Fit& fit) {
  std::array<Quat, kMaxBones> o{};
  // The body's frame: the box's up onto the fit's up, then its forward onto the fit's forward.
  const Vec3 up = normalized(fit.up), fwd = normalized(fit.forward);
  const Quat lift = turn_between({0, 1, 0}, up, {0, 0, 1});
  const Quat body = core::multiply(turn_between(core::rotate(lift, {0, 0, 1}), fwd, up), lift);
  std::array<int32_t, kMaxBones> parent{};
  parent.fill(-1);
  for (int32_t k = 0; k < shape.limits; ++k) parent[shape.limit[k].child] = shape.limit[k].parent;
  std::array<bool, kMaxBones> done{};
  for (int32_t pass = 0; pass <= shape.bones; ++pass) {
    for (int32_t i = 0; i < shape.bones; ++i) {
      if (done[i]) continue;
      const int32_t p = parent[i];
      if (p >= 0 && !done[p]) continue;
      const Quat base = p >= 0 ? o[p] : body;
      const JointDef& a = shape.joint[shape.bone[i].a];
      const JointDef& e = shape.joint[shape.bone[i].b];
      const Vec3 rest = normalized(Vec3{e.x - a.x, e.y - a.y, e.z - a.z});
      const Vec3 now = normalized(sub(fit.joint[shape.bone[i].b], fit.joint[shape.bone[i].a]));
      const Vec3 carried = core::rotate(base, rest);
      Quat q = core::multiply(turn_between(carried, now, detail::any_perpendicular(carried)), base);
      o[i] = core::normalize(q);
      done[i] = true;
    }
  }
  return o;
}

void make_limits(Body& b, const Shape& shape) {
  b.limits = 0;
  b.up.fill(-1);
  for (int32_t k = 0; k < shape.limits; ++k)
    b.up[shape.limit[k].child] = static_cast<int8_t>(shape.limit[k].parent);
  for (int32_t k = 0; k < shape.limits; ++k) {
    const LimitDef& d = shape.limit[k];
    if (d.rigid) continue;
    const BonePoints& p = b.bone[d.parent];
    const BonePoints& c = b.bone[d.child];
    JointLimit& l = b.limit[b.limits++];
    l.parent = d.parent;
    l.child = d.child;
    l.joint = (p.a == c.a || p.a == c.b) ? p.a : p.b;
    l.axis = normalized(d.axis);
    const bool own_centre = d.centre.x != 0 || d.centre.y != 0 || d.centre.z != 0;
    l.centre = own_centre ? normalized(d.centre) : l.axis;
    l.bend = normalized(mad(d.bend, l.centre, -dot(d.bend, l.centre)));
    l.across = cross(l.centre, l.bend);
    for (int32_t q = 0; q < 4; ++q) l.swing[q] = d.swing_deg[q] * kDeg;
    // The centre moved to the middle of the range, the bounds an ellipse about it: a knee's swing
    // is read from halfway through its fold, so no swing the joint allows comes near half a turn
    // from where it is read (see `split`).
    const double mx = 0.5 * (l.swing[0] - l.swing[1]), my = 0.5 * (l.swing[2] - l.swing[3]);
    const double m = std::sqrt(mx * mx + my * my);
    if (m > 1e-9) {
      const Vec3 turn_axis = normalized(cross(l.centre, mad(mul(l.bend, mx), l.across, my)));
      const Quat r = core::from_axis_angle(turn_axis.x, turn_axis.y, turn_axis.z, m);
      l.centre = normalized(core::rotate(r, l.centre));
      l.bend = normalized(core::rotate(r, l.bend));
      l.across = cross(l.centre, l.bend);
      l.mid_bend = mx;
      l.mid_across = my;
      const double a = 0.5 * (l.swing[0] + l.swing[1]), e = 0.5 * (l.swing[2] + l.swing[3]);
      l.swing = {a, a, e, e};
    }
    l.twist_lo = d.twist_lo_deg * kDeg;
    l.twist_hi = d.twist_hi_deg * kDeg;
    // The pose at death inside the bounds: the quarter's half-axes grown to take it in, the twist's
    // range to reach it.
    const Quat rel = core::multiply(conj(b.orient[d.parent]), b.orient[d.child]);
    const Split s = split(rel, l.axis, l.centre, l.bend, l.across);
    double ha = 0, hb = 0;
    int32_t ia = 0, ib = 0;
    quarter(l.swing, s.x, s.y, &ha, &hb, &ia, &ib);
    const double v = outside(s.x, s.y, ha, hb);
    if (v > 1) {
      const double grow = std::sqrt(v);
      l.swing[ia] = ha * grow + kDeathSlack;
      l.swing[ib] = hb * grow + kDeathSlack;
    }
    if (s.twist < l.twist_lo) l.twist_lo = s.twist - kDeathSlack;
    if (s.twist > l.twist_hi) l.twist_hi = s.twist + kDeathSlack;
  }
}

bool hold_limits(Body& b) {
  bool moved = false;
  for (int32_t k = 0; k < b.limits; ++k) {
    const JointLimit& l = b.limit[k];
    const Quat op = orientation(b, l.parent), oc = orientation(b, l.child);
    const Quat rel = core::multiply(conj(op), oc);
    const Split s = split(rel, l.axis, l.centre, l.bend, l.across);
    double ha = 0, hb = 0;
    int32_t ia = 0, ib = 0;
    quarter(l.swing, s.x, s.y, &ha, &hb, &ia, &ib);
    const bool swing_out = outside(s.x, s.y, ha, hb) > 1;
    const bool twist_out = s.twist < l.twist_lo || s.twist > l.twist_hi;
    if (!swing_out && !twist_out) continue;
    // The nearest turn inside: the swing to the nearest point of its ellipse, the twist into its
    // range.
    double x = s.x, y = s.y;
    if (swing_out) nearest_on_ellipse(ha, hb, &x, &y);
    const double tw = !twist_out ? s.twist : s.twist < l.twist_lo ? l.twist_lo : l.twist_hi;
    const Quat want = unsplit(l, x, y, tw);
    // The world turn that would bring the child there.
    const Quat target = core::multiply(op, want);
    const Quat delta = core::multiply(target, conj(oc));
    Vec3 u;
    const double angle = angle_axis(delta, &u);
    if (angle < 1e-12) continue;
    turn_apart(b, l.child, l.joint, u, angle);
    moved = true;
  }
  return moved;
}

JointAngles joint_angles(const Body& b, int32_t k) {
  const JointLimit& l = b.limit[k];
  const Quat rel = core::multiply(conj(orientation(b, l.parent)), orientation(b, l.child));
  JointAngles a = angles_of(rel, l.axis, l.centre, l.bend, l.across);
  a.bend += l.mid_bend / kDeg;
  a.across += l.mid_across / kDeg;
  a.swing = std::sqrt(a.bend * a.bend + a.across * a.across);
  return a;
}

double past_bound(const Body& b, int32_t k) {
  const JointLimit& l = b.limit[k];
  const Quat rel = core::multiply(conj(orientation(b, l.parent)), orientation(b, l.child));
  const Split s = split(rel, l.axis, l.centre, l.bend, l.across);
  double ha = 0, hb = 0;
  int32_t ia = 0, ib = 0;
  quarter(l.swing, s.x, s.y, &ha, &hb, &ia, &ib);
  const double v = outside(s.x, s.y, ha, hb);
  const double swing = v > 1 ? std::sqrt(s.x * s.x + s.y * s.y) * (1 - 1 / std::sqrt(v)) : 0;
  const double twist = s.twist < l.twist_lo   ? l.twist_lo - s.twist
                       : s.twist > l.twist_hi ? s.twist - l.twist_hi
                                              : 0;
  return (swing > twist ? swing : twist) / kDeg;
}

}  // namespace ge::ragdoll
