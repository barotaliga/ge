// The small step. Positions are corrected directly and each correction is shared by weight and
// inertia, so a hand gives way to a chest and not the other way about; the speeds afterwards are
// what the parts were moved by, which takes out exactly the energy a joint, a floor or a dead
// muscle takes out and never puts any in.
//
// - A JOINT is one 3x3 solve that closes the gap between its two ends whole.
// - A RANGE is one turn: from where the child is to the nearest place its angles allow.
// - A TOUCH pushes a ball out along its surface's normal and then holds the skin against sliding
//   with at most `grip` of that push: under it the body sticks, over it it slides and slows.
// - A SLACK JOINT resists being turned (flesh, tendon and fat do), more on a body lying down.
// - WHAT IT BEARS ON takes energy out and never puts any in (speeds_after).
// - MUSCLES are turns toward the angles their nerve wants, never stronger than the muscle is.
//
// ge:summary The corpse solver: joints, ranges, muscles, limbs meeting, contact and friction
// ge:keywords ragdoll solver xpbd joint range swing twist muscle torque friction contact capsule
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#include "ragdoll/corpse_solve.hpp"

#include <algorithm>
#include <cmath>

#include "ragdoll/turn.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::sub;

constexpr double kHangsWide = 1.0;  // how much further a joint held by its skin goes, rad
constexpr double kTurnBack = 2.5;   // rad/s: how fast a range turns a joint back into itself
constexpr double kLeanBack = 100;   // rad/s: and at most how fast what weight pushed it out by
constexpr double kWhips = 20;       // rad/s: a turn this fast is fast for a joint
constexpr double kPinned = 0.12;    // rad past its range: put right again after the ground
constexpr double kLetOut = 0.25;    // heights/s: how fast limbs inside each other come apart
constexpr double kOval = 0.3;       // rad: ranges wider than this both ways are cut round

struct Sym {  // a symmetric 3x3
  double xx = 0, yy = 0, zz = 0, xy = 0, xz = 0, yz = 0;
};

Vec3 times(const Sym& m, const Vec3& v) {
  return {m.xx * v.x + m.xy * v.y + m.xz * v.z, m.xy * v.x + m.yy * v.y + m.yz * v.z,
          m.xz * v.x + m.yz * v.y + m.zz * v.z};
}

Sym inertia_in_world(const Solid& s, const Quat& q) {
  const Vec3 x = turn_vec(q, {1, 0, 0}), y = turn_vec(q, {0, 1, 0}), z = cross(x, y);
  const Vec3& d = s.inv_inertia;
  return {d.x * x.x * x.x + d.y * y.x * y.x + d.z * z.x * z.x,
          d.x * x.y * x.y + d.y * y.y * y.y + d.z * z.y * z.y,
          d.x * x.z * x.z + d.y * y.z * y.z + d.z * z.z * z.z,
          d.x * x.x * x.y + d.y * y.x * y.y + d.z * z.x * z.y,
          d.x * x.x * x.z + d.y * y.x * y.z + d.z * z.x * z.z,
          d.x * x.y * x.z + d.y * y.y * y.z + d.z * z.y * z.z};
}

// Adds to `k` how far the point `r` from a centre gives way to a unit push: |r|x I^-1 x|r|.
void give_way(Sym& k, double inv_mass, const Sym& inv, const Vec3& r) {
  const Vec3 ex = cross(times(inv, cross(r, {1, 0, 0})), r);
  const Vec3 ey = cross(times(inv, cross(r, {0, 1, 0})), r);
  const Vec3 ez = cross(times(inv, cross(r, {0, 0, 1})), r);
  k.xx += inv_mass + ex.x;
  k.yy += inv_mass + ey.y;
  k.zz += inv_mass + ez.z;
  k.xy += ey.x;
  k.xz += ez.x;
  k.yz += ez.y;
}

// x with k x = b, k positive definite, by its square root.
Vec3 answer(const Sym& k, const Vec3& b) {
  const double a = std::sqrt(k.xx), ia = 1 / a;
  const double l1 = k.xy * ia, l2 = k.xz * ia;
  const double d = std::sqrt(k.yy - l1 * l1), id = 1 / d;
  const double l3 = (k.yz - l1 * l2) * id;
  const double f = std::sqrt(k.zz - l2 * l2 - l3 * l3), jf = 1 / f;
  const double u = b.x * ia, v = (b.y - l1 * u) * id, w = (b.z - l2 * u - l3 * v) * jf;
  Vec3 x;
  x.z = w * jf;
  x.y = (v - l3 * x.z) * id;
  x.x = (u - l1 * x.y - l2 * x.z) * ia;
  return x;
}

bool is_trunk(PartKind k) {
  return k == PartKind::belly || k == PartKind::chest || k == PartKind::neck || k == PartKind::head;
}

struct Small {
  std::array<Placed, kMostParts> was;
  std::array<Sym, kMostParts> inv;
  std::array<bool, kMostParts> live{};
};

void push_at(FleshPart& f, const Solid& s, const Sym& inv, const Vec3& r, const Vec3& push) {
  f.at.p = mad(f.at.p, push, s.inv_mass);
  f.at.q = nudged(f.at.q, times(inv, cross(r, push)));
}

// Both sides of joint `i` turned by `t` in all, shared by how easily each turns about it.
void share_turn(Corpse& c, const Small& m, size_t i, size_t up, const Vec3& t) {
  const double a = length(t);
  if (a < 1e-10) return;
  const Vec3 n = mul(t, 1 / a);
  const Vec3 ta = times(m.inv[up], n), tb = times(m.inv[i], n);
  const double l = a / (dot(n, ta) + dot(n, tb));
  c.part[i].at.q = nudged(c.part[i].at.q, mul(tb, l));
  c.part[up].at.q = nudged(c.part[up].at.q, mul(ta, -l));
}

void spin_share(Corpse& c, const Small& m, size_t i, size_t up, const Vec3& n, double impulse) {
  c.part[i].w = mad(c.part[i].w, times(m.inv[i], n), impulse);
  c.part[up].w = mad(c.part[up].w, times(m.inv[up], n), -impulse);
}

void joint_point(Corpse& c, const Small& m, size_t i, size_t up) {
  const Solid &a = c.body->part[up], &b = c.body->part[i];
  FleshPart &fa = c.part[up], &fb = c.part[i];
  const Vec3 ra = turn_vec(fa.at.q, b.at_parent), rb = turn_vec(fb.at.q, b.at_self);
  const Vec3 gap = sub(add(fa.at.p, ra), add(fb.at.p, rb));
  if (dot(gap, gap) < 1e-18) return;
  Sym k;
  give_way(k, a.inv_mass, m.inv[up], ra);
  give_way(k, b.inv_mass, m.inv[i], rb);
  const Vec3 push = answer(k, gap);
  push_at(fb, b, m.inv[i], rb, push);
  push_at(fa, a, m.inv[up], ra, mul(push, -1));
  c.joint[i].pull += length(push);
}

void joint_range(Corpse& c, const Small& m, size_t i, size_t up, double h) {
  const Solid& b = c.body->part[i];
  Joint& j = c.joint[i];
  const Quat base = core::multiply(c.part[up].at.q, b.neutral);
  Quat rel = core::multiply(inverse(base), c.part[i].at.q);
  j.angle = joint_angles(rel);
  std::array<double, 3> to = j.angle;
  bool out = false;
  for (size_t k = 0; k < 3; ++k) {
    const double more = j.hanging ? kHangsWide : 0;
    const double lo = b.lo[k] - j.spare_lo[k] - more, hi = b.hi[k] + j.spare_hi[k] + more;
    if (to[k] < lo) to[k] = lo, out = true;
    if (to[k] > hi) to[k] = hi, out = true;
  }
  // A shoulder or a hip that swings far forward swings less far out: its ways round are an oval,
  // not a box with corners. (A hinge's sideways play is too small to matter.)
  const double rx = to[0] < 0 ? j.spare_lo[0] - b.lo[0] : b.hi[0] + j.spare_hi[0];
  const double rz = to[1] < 0 ? j.spare_lo[1] - b.lo[1] : b.hi[1] + j.spare_hi[1];
  if (rx > kOval && rz > kOval && !j.hanging) {
    const double far = (to[0] / rx) * (to[0] / rx) + (to[1] / rz) * (to[1] / rz);
    if (far > 1) {
      const double in = 1 / std::sqrt(far);
      to[0] *= in, to[1] *= in, out = true;
    }
  }
  const double was_over = j.over;
  j.over = 0;
  if (!out) return;
  const Quat want = core::multiply(base, joint_turn(to));
  Vec3 turn = turn_of(core::multiply(want, inverse(c.part[i].at.q)));
  // A joint far outside its range comes back quickly, not at once: at once is a kick.
  const double size = length(turn);
  if (size < 1e-9) return;
  // What this small step turned it further out is undone whole; what it was out by before comes
  // back slowly, or being put right would throw the limb.
  const Vec3 n = mul(turn, 1 / size);
  const Vec3 went = sub(turn_of(core::multiply(c.part[i].at.q, inverse(m.was[i].q))),
                        turn_of(core::multiply(c.part[up].at.q, inverse(m.was[up].q))));
  // Weight that leans on the joint after it was put right adds a little each time: that goes too.
  const double leant = std::clamp(size - was_over, 0.0, kLeanBack * h);
  const double back = std::min(size, std::max(0.0, -dot(went, n)) + kTurnBack * h + leant);
  share_turn(c, m, i, up, mul(n, back));
  j.over = size - back;
}

// The muscle's turn on joint `i` over a small step, and the flesh's own resistance.
void joint_muscle(Corpse& c, const CorpseSettings& set, const Small& m, size_t i, size_t up,
                  double h) {
  const Solid& b = c.body->part[i];
  const Joint& j = c.joint[i];
  const Muscle& u = c.nerves.muscle[i];
  const Vec3 rel = sub(c.part[i].w, c.part[up].w);
  // Flesh resists the turn by itself: a share of it lost a second.
  const double spin = length(rel);
  if (spin > 1e-9) {
    const bool down = c.touching[i] || c.touching[up];
    // Much more of one no living joint reaches: a hand is not a whip's end.
    const double wild = spin / kWhips;
    const double rate = (3.0 / b.loose) * (down ? 2.5 : 1.0) * (1 + wild * wild * wild);
    const Vec3 n = mul(rel, 1 / spin);
    const double turns = dot(n, times(m.inv[i], n)) + dot(n, times(m.inv[up], n));
    spin_share(c, m, i, up, n, -spin * (rate * h / (1 + rate * h)) / turns);
  }
  const double most = b.muscle * length(set.gravity) * c.height;
  if (most <= 0 || (u.tone <= 0 && u.jerk == 0 && u.jerk_side == 0)) return;
  const Quat base = core::multiply(c.part[up].at.q, b.neutral);
  const Vec3 bend = turn_vec(base, {1, 0, 0}), swing = turn_vec(base, {0, 0, 1});
  const Vec3 bone = turn_vec(c.part[i].at.q, {0, 1, 0});
  if (u.tone > 0) {
    const Vec3 off = add(mad(mul(bend, u.now[0] - j.angle[0]), swing, u.now[1] - j.angle[1]),
                         mul(bone, u.now[2] - j.angle[2]));
    const double full = most * u.tone;
    const double stiff = full / 0.22, damp = 0.09 * stiff;  // full strength at 13 degrees off
    const Vec3 w = sub(c.part[i].w, c.part[up].w);
    const Vec3 ask = mad(mul(off, stiff), w, -damp);
    const double size = length(ask);
    if (size > 1e-12) {
      const Vec3 n = mul(ask, 1 / size);
      const double turns = dot(n, times(m.inv[i], n)) + dot(n, times(m.inv[up], n));
      const double soft = size / (1 + h * turns * (damp + h * stiff));
      spin_share(c, m, i, up, n, h * std::min(soft, full));
    }
  }
  if (u.jerk != 0) spin_share(c, m, i, up, bend, h * most * u.jerk);
  if (u.jerk_side != 0) spin_share(c, m, i, up, swing, h * most * u.jerk_side);
}

// Limbs against limbs: two parts as round-ended rods, kept from passing through each other.
void meet(Corpse& c, Small& m, size_t k, double h) {
  const size_t ia = c.pair[k][0], ib = c.pair[k][1];
  if (!m.live[ia] && !m.live[ib]) return;
  const Solid &a = c.body->part[ia], &b = c.body->part[ib];
  FleshPart &fa = c.part[ia], &fb = c.part[ib];
  const Vec3 gap = sub(fb.at.p, fa.at.p);
  const double far = a.reach + b.reach;
  if (dot(gap, gap) > far * far) return;
  const double rada = 0.85 * std::min(a.half.x, a.half.z),
               radb = 0.85 * std::min(b.half.x, b.half.z);
  const double la = std::max(a.half.y - rada, 0.0), lb = std::max(b.half.y - radb, 0.0);
  const Vec3 da = turn_vec(fa.at.q, {0, 1, 0}), db = turn_vec(fb.at.q, {0, 1, 0});
  // The nearest points of the two rods.
  const double ab = dot(da, db), ag = dot(da, gap), bg = dot(db, gap);
  const double den = 1 - ab * ab;
  double s = den > 1e-6 ? std::clamp((ag - ab * bg) / den, -la, la) : 0;
  const double t = std::clamp(ab * s - bg, -lb, lb);
  s = std::clamp(ab * t + ag, -la, la);
  const Vec3 ra = mul(da, s), rb = mul(db, t);
  const Vec3 way = add(gap, sub(rb, ra));
  const double d = length(way), need = rada + radb - c.pair_spare[k];
  if (d >= need || d < 1e-9) return;
  const Vec3 n = mul(way, 1 / d);
  const Vec3 pa = mad(ra, n, rada), pb = mad(rb, n, -radb);
  const Vec3 ca = cross(pa, n), cb = cross(pb, n);
  // A resting piece does not give way.
  const double give_a = m.live[ia] ? a.inv_mass + dot(ca, times(m.inv[ia], ca)) : 0;
  const double give_b = m.live[ib] ? b.inv_mass + dot(cb, times(m.inv[ib], cb)) : 0;
  // What this small step brought them nearer by is undone; what they were in each other by before
  // eases out, or two limbs pressed together would keep throwing each other off.
  const auto went = [&](const FleshPart& f, const Placed& was, const Vec3& r) {
    return sub(add(f.at.p, r), add(was.p, turn_vec(was.q, unturn_vec(f.at.q, r))));
  };
  double nearer = 0;
  if (m.live[ia]) nearer += dot(went(fa, m.was[ia], pa), n);
  if (m.live[ib]) nearer -= dot(went(fb, m.was[ib], pb), n);
  const double undone = std::min(need - d, std::max(nearer, 0.0));
  const double l = undone / (give_a + give_b);
  if (m.live[ia]) push_at(fa, a, m.inv[ia], pa, mul(n, -l));
  if (m.live[ib]) push_at(fb, b, m.inv[ib], pb, mul(n, l));
  const double eased = std::min(need - d - undone, kLetOut * c.height * h) /
                       (a.inv_mass * m.live[ia] + b.inv_mass * m.live[ib]);
  const auto ease = [&](size_t part, double by) {
    if (!m.live[part]) return;
    const Vec3 shift = mul(n, by * eased * c.body->part[part].inv_mass);
    c.part[part].at.p = add(c.part[part].at.p, shift);
    m.was[part].p = add(m.was[part].p, shift);
  };
  ease(ia, -1);
  ease(ib, 1);
}

void bear(Corpse& c, const CorpseSettings& set, const Small& m, size_t i) {
  const Solid& s = c.body->part[i];
  FleshPart& f = c.part[i];
  for (int32_t b = 0; b < s.balls; ++b) {
    const Vec3& own = s.ball[static_cast<size_t>(b)];
    for (Touch& t : c.touch[i * kPartBalls + static_cast<size_t>(b)]) {
      if (!t.on) continue;
      const Vec3 off = turn_vec(f.at.q, own);
      const double depth = dot(sub(t.at, add(f.at.p, off)), t.normal) - t.sunk;
      if (depth <= 0) continue;
      c.touching[i] = true;
      const Vec3 r = mad(off, t.normal, -s.ball_r);
      const Vec3 rn = cross(r, t.normal);
      const double push = depth / (s.inv_mass + dot(rn, times(m.inv[i], rn)));
      const Vec3 own_r = unturn_vec(f.at.q, r);
      push_at(f, s, m.inv[i], r, mul(t.normal, push));
      // How far the skin there slid over the surface in this small step.
      const Vec3 r2 = turn_vec(f.at.q, own_r);
      const Vec3 went = sub(add(f.at.p, r2), add(m.was[i].p, turn_vec(m.was[i].q, own_r)));
      const Vec3 slid = mad(went, t.normal, -dot(went, t.normal));
      const double way = length(slid);
      if (way < 1e-12) continue;
      const Vec3 n = mul(slid, -1 / way);
      const Vec3 rt = cross(r2, n);
      const double hold = way / (s.inv_mass + dot(rt, times(m.inv[i], rt)));
      push_at(f, s, m.inv[i], r2, mul(n, std::min(hold, set.grip * push)));
    }
  }
}

double energy_of(const Solid& s, const FleshPart& f) {
  const Vec3 w = unturn_vec(f.at.q, f.w);
  return s.mass * dot(f.v, f.v) + s.inertia.x * w.x * w.x + s.inertia.y * w.y * w.y +
         s.inertia.z * w.z * w.z;
}

// The speeds the parts really had, from how far they got. A piece that bears on something can only
// have lost by that: what several corrections at once put in on top is taken out again, so weight
// on a folded leg never sets it shaking. It is taken from the parts that gained, or a shaking foot
// would hold up the trunk falling over it.
void speeds_after(Corpse& c, const Small& m, double h) {
  const auto n = static_cast<size_t>(c.parts);
  std::array<double, kMostParts> had{}, has{}, grew{}, grown{};
  std::array<bool, kMostParts> borne{};
  const double per_s = 1 / h;
  for (size_t i = 0; i < n; ++i) {
    if (!m.live[i]) continue;
    const Solid& s = c.body->part[i];
    FleshPart& f = c.part[i];
    const auto r = static_cast<size_t>(c.island[i]);
    const double before = energy_of(s, f);
    had[r] += before;
    borne[r] = borne[r] || c.touching[i];
    f.v = mul(sub(f.at.p, m.was[i].p), per_s);
    const Quat d = core::multiply(f.at.q, inverse(m.was[i].q));
    const double k = (d.w < 0 ? -2.0 : 2.0) * per_s;
    f.w = {d.x * k, d.y * k, d.z * k};
    const double after = energy_of(s, f);
    has[r] += after;
    grew[i] = std::max(after - before, 0.0);
    grown[r] += grew[i];
  }
  for (size_t i = 0; i < n; ++i) {
    const auto r = static_cast<size_t>(c.island[i]);
    if (!m.live[i] || !borne[r] || has[r] <= had[r] || grew[i] <= 0) continue;
    const double lost = (has[r] - had[r]) * grew[i] / grown[r];
    const double keep = std::sqrt(std::max(0.0, 1 - lost / energy_of(c.body->part[i], c.part[i])));
    c.part[i].v = mul(c.part[i].v, keep);
    c.part[i].w = mul(c.part[i].w, keep);
  }
}

}  // namespace

Vec3 spun(const Solid& s, const Quat& q, const Vec3& v) {
  Vec3 l = unturn_vec(q, v);
  l = {l.x * s.inv_inertia.x, l.y * s.inv_inertia.y, l.z * s.inv_inertia.z};
  return turn_vec(q, l);
}

void small_step(Corpse& c, const CorpseSettings& set, double h, const Vec3& tip) {
  Small m;
  const auto n = static_cast<size_t>(c.parts);
  const bool even = (c.steps & 1) == 0;
  for (size_t i = 0; i < n; ++i) {
    m.live[i] = !c.asleep[static_cast<size_t>(c.island[i])];
    if (m.live[i]) m.inv[i] = inertia_in_world(c.body->part[i], c.part[i].at.q);
  }
  for (size_t i = 1; i < n; ++i)
    if (m.live[i] && c.body->part[i].parent >= 0 && !c.joint[i].torn)
      joint_muscle(c, set, m, i, static_cast<size_t>(c.body->part[i].parent), h);
  for (size_t i = 0; i < n; ++i) {
    if (!m.live[i]) continue;
    FleshPart& f = c.part[i];
    m.was[i] = f.at;
    f.v = mad(f.v, set.gravity, h);
    if (c.squats && is_trunk(c.body->part[i].kind)) f.v = mad(f.v, tip, h);
    f.at.p = mad(f.at.p, f.v, h);
    f.at.q = nudged(f.at.q, mul(f.w, h));
  }
  for (size_t k = 1; k < n; ++k) {
    const size_t i = even ? k : n - k;
    if (!m.live[i] || c.body->part[i].parent < 0 || c.joint[i].torn) continue;
    const auto up = static_cast<size_t>(c.body->part[i].parent);
    joint_range(c, m, i, up, h);
    joint_point(c, m, i, up);
  }
  for (size_t k = 0; k < static_cast<size_t>(c.pairs); ++k)
    if (c.pair_near[k]) meet(c, m, k, h);
  for (size_t i = 0; i < n; ++i)
    if (m.live[i]) bear(c, set, m, i);
  // A foot flat on the ground under a leg that falls sideways: the ground must not have the last
  // word over the ankle. Nor may it over any joint of a body that lies: it comes to rest so.
  for (size_t i = 1; i < n; ++i) {
    if (!m.live[i] || c.body->part[i].parent < 0 || c.joint[i].torn) continue;
    const bool pinned = c.joint[i].over >= kPinned;
    if (!pinned && !c.lying) continue;
    const auto up = static_cast<size_t>(c.body->part[i].parent);
    if (pinned) joint_range(c, m, i, up, h);
    joint_point(c, m, i, up);
  }
  speeds_after(c, m, h);
}

}  // namespace ge::ragdoll
