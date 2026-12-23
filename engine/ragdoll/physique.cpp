// The measuring: each part's frame off its bone, its size off the skin over it, and from
// those its weight, inertia, joint and balls.
//
// - FRAMES. A part's y is its bone. Its x is the body's right turned the short way with the bone
//   from the stance to the marked pose; where a limb is already bent at its elbow or knee, the
//   bend itself says which way the joint folds, and that axis is taken instead, more the more it
//   is bent. The two bones of the limb share it.
// - SIZE. Half the spread of the skin over it along x and z, cut at the outermost twelfth so
//   a strap or a spike does not fatten a limb; along y the bone's own length.
// - INERTIA is a solid ellipsoid-ended box's, and no axis less than a quarter of the largest: a
//   needle-thin spin about a forearm's own length would need far smaller steps than a body does.
//
// ge:summary Measures each part's frame, size, weight, inertia, joint and balls off the mesh
// ge:keywords ragdoll make_physique bind_frames hinge-axis volume density half-extent ball
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#include "ragdoll/physique.hpp"

#include <algorithm>
#include <vector>

#include "ragdoll/turn.hpp"

namespace ge::ragdoll {

namespace {

using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

constexpr double kRad = 3.14159265358979323846 / 180;

// The rotation whose columns are the unit right-handed axes x, y, z.
Quat quat_of_axes(const Vec3& x, const Vec3& y, const Vec3& z) {
  Quat q{};
  const double t = x.x + y.y + z.z;
  if (t > 0) {
    q = {y.z - z.y, z.x - x.z, x.y - y.x, 1 + t};
  } else if (x.x > y.y && x.x > z.z) {
    q = {1 + x.x - y.y - z.z, x.y + y.x, x.z + z.x, y.z - z.y};
  } else if (y.y > z.z) {
    q = {x.y + y.x, 1 + y.y - x.x - z.z, y.z + z.y, z.x - x.z};
  } else {
    q = {x.z + z.x, y.z + z.y, 1 + z.z - x.x - y.y, x.y - y.x};
  }
  return core::normalize(q);
}

Quat frame_from(const Vec3& along, const Vec3& hinge) {
  const Vec3 y = normalized(along);
  const Vec3 x = normalized(mad(hinge, y, -dot(hinge, y)));
  return quat_of_axes(x, y, cross(x, y));
}

double cut_spread(std::vector<double>& v) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  const size_t cut = v.size() / 12;
  return 0.5 * (v[v.size() - 1 - cut] - v[cut]);
}

double cut_middle(const std::vector<double>& v) {  // sorted by cut_spread
  if (v.empty()) return 0;
  const size_t cut = v.size() / 12;
  return 0.5 * (v[v.size() - 1 - cut] + v[cut]);
}

bool is_limb_root(PartKind k) { return k == PartKind::upper_arm || k == PartKind::thigh; }
bool is_hinge(PartKind k) { return k == PartKind::forearm || k == PartKind::shin; }

double density(const Part& p) {
  if (p.tissue == Tissue::machine) return 1.8;
  if (p.tissue == Tissue::gear) return 0.45;  // the players' guns are drawn bigger than life
  if (p.tissue == Tissue::bone) return 1.3;
  // A trunk's skin is partly under its limbs', so it measures small.
  if (p.kind == PartKind::pelvis) return 2.0;
  return p.kind == PartKind::belly || p.kind == PartKind::chest ? 1.5 : 1.0;
}

void put_balls(Solid& s) {
  const double r = std::min({s.half.x, s.half.y, s.half.z});
  s.ball_r = 0.92 * r;
  // The two longest ways that are long enough to need a ball at each end.
  std::array<double, 3> h{s.half.x - r, s.half.y - r, s.half.z - r};
  std::array<int32_t, 3> order{0, 1, 2};
  std::sort(order.begin(), order.end(), [&](int32_t a, int32_t b) {
    return h[static_cast<size_t>(a)] > h[static_cast<size_t>(b)];
  });
  const auto a = static_cast<size_t>(order[0]), b = static_cast<size_t>(order[1]);
  const bool two = h[a] > 0.3 * r, four = two && h[b] > 0.35 * r;
  s.balls = four ? 4 : two ? 2 : 1;
  for (int32_t i = 0; i < s.balls; ++i) {
    std::array<double, 3> c{0, 0, 0};
    if (two) c[a] = (i & 1) != 0 ? h[a] : -h[a];
    if (four) c[b] = (i & 2) != 0 ? h[b] : -h[b];
    s.ball[static_cast<size_t>(i)] = {c[0], c[1], c[2]};
  }
}

}  // namespace

Skeleton scaled_to(const Skeleton& skeleton, double mesh_height) {
  Skeleton s = skeleton;
  if (s.height <= 0 || mesh_height <= 0) return s;
  const double k = mesh_height / s.height;
  for (int32_t i = 0; i < s.parts; ++i) {
    Part& p = s.part[static_cast<size_t>(i)];
    p.from = mul(p.from, k);
    p.to = mul(p.to, k);
    for (Vec3& q : p.pieces) q = mul(q, k);
    p.thick *= k;
  }
  s.height = mesh_height;
  return s;
}

void bind_frames(const Skeleton& s, std::span<Quat> out) {
  const Vec3 up{0, 1, 0};
  const Vec3 fwd = normalized(Vec3{s.forward.x, 0, s.forward.z});
  const Vec3 right = cross(fwd, up);
  const auto n = static_cast<size_t>(s.parts);
  std::vector<Vec3> along(n), hinge(n);
  for (size_t i = 0; i < n; ++i) {
    const Part& p = s.part[i];
    along[i] = normalized(sub(p.to, p.from));
    if (length(along[i]) < 0.5) along[i] = up;
    const Quat st = quat_of(mul(right, p.stance * kRad));
    hinge[i] = turn_vec(quat_between(turn_vec(st, up), along[i]), right);
  }
  // A bent elbow or knee shows its own axis.
  for (size_t i = 0; i < n; ++i) {
    const Part& p = s.part[i];
    if (!is_hinge(p.kind) || p.parent < 0) continue;
    const auto up_i = static_cast<size_t>(p.parent);
    if (!is_limb_root(s.part[up_i].kind)) continue;
    Vec3 bend = cross(along[up_i], along[i]);
    const double sine = length(bend);
    if (p.kind == PartKind::shin) bend = mul(bend, -1);
    if (sine < 1e-6) continue;
    const double share = detail::ramp(0.15, 0.5, sine);
    const Vec3 axis = mul(bend, 1 / sine);
    hinge[up_i] = normalized(mad(mul(hinge[up_i], 1 - share), axis, share));
    hinge[i] = normalized(mad(mul(hinge[i], 1 - share), axis, share));
    // What hangs on the limb follows it.
    for (size_t c = i + 1; c < n; ++c)
      if (s.part[c].parent == static_cast<int32_t>(i) && s.part[c].kind == PartKind::hand)
        hinge[c] = turn_vec(quat_between(along[i], along[c]), hinge[i]);
  }
  for (size_t i = 0; i < n; ++i) out[i] = frame_from(along[i], hinge[i]);
}

Physique make_physique(const Skeleton& s, std::span<const Vec3> skin,
                       std::span<const uint8_t> owner) {
  Physique f;
  f.parts = s.parts;
  f.height = s.height;
  f.stands = s.stands;
  const auto n = static_cast<size_t>(s.parts);
  std::array<Quat, kMostParts> q;
  bind_frames(s, q);
  double total = 0;
  for (size_t i = 0; i < n; ++i) {
    const Part& p = s.part[i];
    const KindDef& k = kind_def(p.kind);
    Solid& b = f.part[i];
    b.parent = p.parent;
    b.kind = p.kind;
    b.tissue = p.tissue;
    b.side = p.side;
    b.bind_q = q[i];
    const Vec3 mid = mul(detail::add(p.from, p.to), 0.5);
    const double bone = length(sub(p.to, p.from));
    std::vector<double> xs, ys, zs;
    for (size_t v = 0; v < skin.size(); ++v) {
      if (owner[v] != i) continue;
      const Vec3 l = unturn_vec(q[i], sub(skin[v], mid));
      xs.push_back(l.x);
      ys.push_back(l.y);
      zs.push_back(l.z);
    }
    const double least = 0.012 * s.height;
    Vec3 centre{0, 0, 0};
    if (p.thick > 0 || xs.size() < 4) {
      const double r = p.thick > 0 ? p.thick : std::max(least, 0.2 * bone);
      b.half = {r, std::max(0.5 * bone, r), r};
    } else {
      b.half.x = std::max(cut_spread(xs), least);
      b.half.z = std::max(cut_spread(zs), least);
      const double ylen = cut_spread(ys), ymid = cut_middle(ys);
      // A gun is longer than the grip it hangs by; a limb is as long as its bone, or a little
      // more where its skin goes on past the joint (a boot's top, a chest with no belly below).
      const bool own_length = p.kind == PartKind::gear || p.kind == PartKind::head ||
                              p.kind == PartKind::hand || p.kind == PartKind::foot ||
                              p.kind == PartKind::body;
      double low = ymid - ylen, high = ymid + ylen;
      if (!own_length) {
        const double past = p.side != 0 ? 0.6 * bone : bone;
        low = std::clamp(low, -0.5 * bone - past, -0.5 * bone);
        high = std::clamp(high, 0.5 * bone, 0.5 * bone + past);
      }
      b.half.y = std::max(0.5 * (high - low), least);
      centre = {cut_middle(xs), 0.5 * (high + low), cut_middle(zs)};
    }
    b.bind_p = detail::add(mid, turn_vec(q[i], centre));
    const double volume = b.half.x * b.half.y * b.half.z;
    b.mass = volume * density(p);
    total += b.mass;
    b.muscle = p.tissue == Tissue::flesh ? k.muscle : p.tissue == Tissue::machine ? k.muscle : 0;
    b.strength = k.strength * p.strength;
    b.loose = k.loose;
    // The side and twist are written for the body's left; the right limb mirrors them.
    const double m = p.side < 0 ? -1 : 1;
    b.lo = {p.flex.lo * kRad, (m > 0 ? p.side_way.lo : -p.side_way.hi) * kRad,
            (m > 0 ? p.twist.lo : -p.twist.hi) * kRad};
    b.hi = {p.flex.hi * kRad, (m > 0 ? p.side_way.hi : -p.side_way.lo) * kRad,
            (m > 0 ? p.twist.hi : -p.twist.lo) * kRad};
  }
  double floored = 0;
  for (size_t i = 0; i < n; ++i) floored += std::max(f.part[i].mass / total, 0.004);
  for (size_t i = 0; i < n; ++i) {
    Solid& b = f.part[i];
    b.mass = std::max(b.mass / total, 0.004) / floored;
    b.inv_mass = 1 / b.mass;
    const Vec3 h2{b.half.x * b.half.x, b.half.y * b.half.y, b.half.z * b.half.z};
    b.inertia = mul({h2.y + h2.z, h2.x + h2.z, h2.x + h2.y}, b.mass * 0.27);
    const double most = std::max({b.inertia.x, b.inertia.y, b.inertia.z});
    b.inertia.x = std::max(b.inertia.x, 0.25 * most);
    b.inertia.y = std::max(b.inertia.y, 0.25 * most);
    b.inertia.z = std::max(b.inertia.z, 0.25 * most);
    b.inv_inertia = {1 / b.inertia.x, 1 / b.inertia.y, 1 / b.inertia.z};
    put_balls(b);
    b.reach = length(b.half);
    const Part& p = s.part[i];
    b.at_self = unturn_vec(b.bind_q, sub(p.from, b.bind_p));
    if (p.parent < 0) continue;
    const Solid& up = f.part[static_cast<size_t>(p.parent)];
    b.at_parent = unturn_vec(up.bind_q, sub(p.from, up.bind_p));
    b.neutral = p.as_marked
                    ? core::multiply(inverse(up.bind_q), b.bind_q)
                    : quat_of({(p.stance - s.part[static_cast<size_t>(p.parent)].stance) * kRad,
                               0, 0});
  }
  return f;
}

}  // namespace ge::ragdoll
