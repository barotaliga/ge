// The limp body's build (points, rigid bones, joint ranges, hinges and tone from a fitted shape)
// and its step: Verlet, one sweep per point into the world, the links solved with the contact
// planes held, a second sweep so no solve pushes a point through a wall, then the contacts'
// friction; and the blow shared out over the bone it lands on and the whole body.
//
// ge:summary The limp body's build from a fit, its Verlet step with contacts, and the blow
// ge:keywords ragdoll make_body step_body strike verlet links contacts friction tone sleep
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#include "ragdoll/body.hpp"

#include <cmath>
#include <cstring>

#include "core/libm/libm.hpp"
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
// Passes over the links after the second sweep has stopped a point.
constexpr int32_t kSettlePasses = 4;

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

// `passes` over every link (tone links at `tone`), each followed by every point held on the far
// side of its contact plane.
void solve(Body& b, int32_t passes, double tone) {
  for (int32_t it = 0; it < passes; ++it) {
    for (int32_t k = 0; k < b.links; ++k) {
      const Link& l = b.link[k];
      if (l.kind == kTone) {
        if (tone > 0) satisfy(b, l, tone);
      } else {
        satisfy(b, l, 1);
      }
    }
    for (int32_t i = 0; i < b.points; ++i) {
      const Vec3& n = b.touch_n[i];
      if (n.x == 0 && n.y == 0 && n.z == 0) continue;
      const double into = dot(sub(b.at[i], b.touch_at[i]), n);
      if (into < 0) b.at[i] = mad(b.at[i], n, -into);
    }
  }
}

}  // namespace

Body make_body(const Shape& shape, const Fit& pose, const Vec3& velocity, const Settings& s) {
  Body b;
  b.s = s;
  b.height = pose.height;
  if (b.s.sleep_speed <= 0) b.s.sleep_speed = 0.01 * pose.height;
  std::array<double, kMaxPoints> mass{};
  for (int32_t j = 0; j < shape.joints; ++j) {
    b.at[j] = pose.joint[j];
    b.radius[j] = 0;
  }
  b.points = shape.joints;
  double total = 0;
  for (int32_t i = 0; i < shape.bones; ++i) total += shape.bone[i].mass;
  for (int32_t i = 0; i < shape.bones; ++i) {
    const BoneDef& d = shape.bone[i];
    const double th = pose.thickness[i];
    const Vec3 a = b.at[d.a], e = b.at[d.b];
    const Vec3 axis = normalized(sub(e, a));
    // The front: the body's forward off the axis; for a bone lying along it, the body's up.
    Vec3 front = mad(pose.forward, axis, -dot(pose.forward, axis));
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
    b.radius[d.a] = th > b.radius[d.a] ? th : b.radius[d.a];
    b.radius[d.b] = th > b.radius[d.b] ? th : b.radius[d.b];
    const double m = 0.25 * shape.bone[i].mass / total;
    for (uint8_t p : {bp.a, bp.b, bp.front, bp.side}) mass[p] += m;
    const uint8_t q[4] = {bp.a, bp.b, bp.front, bp.side};
    for (int32_t x = 0; x < 4; ++x)
      for (int32_t y = x + 1; y < 4; ++y) add_rigid(b, q[x], q[y]);
  }
  b.bones = shape.bones;
  for (int32_t i = 0; i < b.points; ++i) b.inv_mass[i] = mass[i] > 0 ? 1 / mass[i] : 0;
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
    if (d.hinge != 0) {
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
  const double keep = 1 - s.drag_per_s * dt > 0 ? 1 - s.drag_per_s * dt : 0;
  const Vec3 fall = mul(s.gravity, dt * dt);
  double slack = s.slack_s > 0 ? 1 - b.t_s / s.slack_s : 0;
  slack = slack < 0 ? 0 : slack;
  const double tone = s.tone * slack;
  std::array<Vec3, kMaxPoints> start;
  for (int32_t i = 0; i < b.points; ++i) {
    const Vec3 v = mul(sub(b.at[i], b.last[i]), keep);
    start[i] = b.at[i];
    b.last[i] = b.at[i];
    b.at[i] = add(add(b.at[i], v), fall);
    b.touch_n[i] = {0, 0, 0};
    if (world.sweep) {
      const Contact c = world.sweep(world.ctx, start[i], b.at[i], b.radius[i]);
      if (c.hit) {
        b.at[i] = c.at;
        b.touch_at[i] = c.at;
        b.touch_n[i] = c.normal;
      }
    }
  }
  solve(b, s.iterations, tone);
  // A second sweep from where each point started: a solve may have pushed one through a surface
  // no first sweep met. A point stopped here gets that surface as its plane, and a short solve
  // settles the links round it.
  bool met = false;
  for (int32_t i = 0; i < b.points; ++i) {
    if (!world.sweep) break;
    const Contact c = world.sweep(world.ctx, start[i], b.at[i], b.radius[i]);
    if (!c.hit) continue;
    b.at[i] = c.at;
    const Vec3& n = b.touch_n[i];
    if (n.x == 0 && n.y == 0 && n.z == 0) b.touch_at[i] = c.at, b.touch_n[i] = c.normal;
    met = true;
  }
  if (met) solve(b, kSettlePasses, tone);
  double fastest = 0;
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
    const double sp = dot(v, v);
    fastest = sp > fastest ? sp : fastest;
  }
  b.t_s += dt;
  const double limit = s.sleep_speed * dt;
  b.still_s = fastest < limit * limit ? b.still_s + dt : 0;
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

}  // namespace ge::ragdoll
