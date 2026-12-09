// Binding a mesh to a limp body (the nearest bone, blended with the next one at a joint they
// share) and posing it from the body's bones' frames.
//
// ge:summary The skin's bind by nearest bones and its pose from the bones' frames
// ge:keywords ragdoll skin bind_skin pose_skin bone_frame blend
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#include "ragdoll/skin.hpp"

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

// How deep `p` lies in the bone's capsule: its distance from the axis as a share of the bone's
// capsule radius, so a chest's flank goes to the spine and not the thin arm hanging beside it.
double axis_distance(const Body& b, int32_t bone, const Vec3& p) {
  const Vec3 a = b.at[b.bone[bone].a], e = b.at[b.bone[bone].b];
  const Vec3 ab = sub(e, a);
  const double l2 = dot(ab, ab);
  double t = l2 > 0 ? dot(sub(p, a), ab) / l2 : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  const double th = b.capsule[bone];
  return length(sub(p, mad(a, ab, t))) / (th > 0 ? th : 1);
}

bool share_joint(const BonePoints& x, const BonePoints& y) {
  return x.a == y.a || x.a == y.b || x.b == y.a || x.b == y.b;
}

Vec3 to_local(const BoneFrame& f, const Vec3& d) {
  return {dot(d, f.axis), dot(d, f.front), dot(d, f.side)};
}

Vec3 to_world(const BoneFrame& f, const Vec3& l) {
  return mad(mad(mul(f.axis, l.x), f.front, l.y), f.side, l.z);
}

}  // namespace

BoneFrame bone_frame(const Body& b, int32_t bone) {
  const BonePoints& bp = b.bone[bone];
  BoneFrame f;
  f.origin = b.at[bp.a];
  f.axis = normalized(sub(b.at[bp.b], b.at[bp.a]));
  const Vec3 mid = mul(add(b.at[bp.a], b.at[bp.b]), 0.5);
  const Vec3 out = sub(b.at[bp.front], mid);
  f.front = normalized(mad(out, f.axis, -dot(out, f.axis)));
  f.side = cross(f.axis, f.front);
  return f;
}

Skin bind_skin(const Body& b, std::span<const Vec3> verts, std::span<const Vec3> normals) {
  Skin s;
  s.verts.resize(verts.size());
  std::array<BoneFrame, kMaxBones> frames;
  for (int32_t i = 0; i < b.bones; ++i) frames[i] = bone_frame(b, i);
  for (size_t v = 0; v < verts.size(); ++v) {
    const Vec3& p = verts[v];
    int32_t first = 0;
    double d1 = 1e300;
    for (int32_t i = 0; i < b.bones; ++i) {
      const double d = axis_distance(b, i, p);
      if (d < d1) d1 = d, first = i;
    }
    int32_t second = first;
    double d2 = 1e300;
    for (int32_t i = 0; i < b.bones; ++i) {
      if (i == first || !share_joint(b.bone[i], b.bone[first])) continue;
      const double d = axis_distance(b, i, p);
      if (d < d2) d2 = d, second = i;
    }
    // The second bone's share: half at equal distances, none once it is twice as far.
    double w2 = 0;
    if (second != first && d1 + d2 > 0) {
      double fade = d1 > 0 ? (2 * d1 - d2) / d1 : (d2 > 0 ? 0 : 1);
      fade = fade < 0 ? 0 : fade > 1 ? 1 : fade;
      w2 = d1 / (d1 + d2) * fade;
      if (d1 == 0 && d2 == 0) w2 = 0.5;
    }
    Bound& out = s.verts[v];
    out.bone[0] = static_cast<uint8_t>(first);
    out.bone[1] = static_cast<uint8_t>(second);
    out.weight = 1 - w2;
    for (int32_t k = 0; k < 2; ++k) {
      const BoneFrame& f = frames[out.bone[k]];
      out.local[k] = to_local(f, sub(p, f.origin));
      out.normal[k] = normals.empty() ? Vec3{0, 0, 0} : to_local(f, normals[v]);
    }
  }
  return s;
}

void pose_skin(const Body& b, const Skin& s, std::span<Vec3> verts, std::span<Vec3> normals) {
  std::array<BoneFrame, kMaxBones> frames;
  for (int32_t i = 0; i < b.bones; ++i) frames[i] = bone_frame(b, i);
  for (size_t v = 0; v < s.verts.size() && v < verts.size(); ++v) {
    const Bound& u = s.verts[v];
    const BoneFrame& f0 = frames[u.bone[0]];
    const BoneFrame& f1 = frames[u.bone[1]];
    const Vec3 p0 = add(f0.origin, to_world(f0, u.local[0]));
    const Vec3 p1 = add(f1.origin, to_world(f1, u.local[1]));
    verts[v] = add(mul(p0, u.weight), mul(p1, 1 - u.weight));
    if (v < normals.size()) {
      const Vec3 n = add(mul(to_world(f0, u.normal[0]), u.weight),
                         mul(to_world(f1, u.normal[1]), 1 - u.weight));
      normals[v] = normalized(n);
    }
  }
}

}  // namespace ge::ragdoll
