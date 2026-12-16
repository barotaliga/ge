// A limp body's head bone, the eye on it and its turn since death, and the body's spin.
//
// ge:summary A limp body's head bone, its eye and turn since death, and the body's spin
// ge:keywords ragdoll head head_bone head_pose spin_of eye death-camera inertia tensor
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#include "ragdoll/head.hpp"

#include <string_view>

#include "detail/vec.hpp"

namespace ge::ragdoll {

using detail::cross;
using detail::dot;
using detail::mad;
using detail::mul;
using detail::sub;

int32_t head_bone(const Shape& shape, const Body& body, const Vec3& up) {
  const int32_t n = body.bones < shape.bones ? body.bones : shape.bones;
  for (int32_t i = 0; i < n; ++i) {
    const char* name = shape.joint[shape.bone[i].b].name;
    if (name == nullptr) continue;
    const std::string_view s{name};
    if (s == "head" || s == "nose") return i;
  }
  int32_t best = -1;
  double high = 0;
  for (int32_t i = 0; i < n; ++i) {
    const uint8_t end = shape.bone[i].b;
    bool leaf = true;
    for (int32_t k = 0; k < n && leaf; ++k) leaf = shape.bone[k].a != end;
    if (!leaf) continue;
    const double h = dot(body.at[body.bone[i].b], up);
    if (best < 0 || h > high) best = i, high = h;
  }
  if (best < 0 && n > 0) best = 0;
  return best;
}

HeadPose head_pose(const Body& body, int32_t bone, double along) {
  HeadPose h;
  if (bone < 0 || bone >= body.bones) return h;
  const BonePoints& bp = body.bone[bone];
  h.eye = mad(body.at[bp.a], sub(body.at[bp.b], body.at[bp.a]), along);
  h.turn = body.turn[bone];
  return h;
}

Vec3 spin_of(const Body& body) {
  // The centre of mass and its velocity, then the angular momentum and the inertia tensor about
  // it; the spin is the tensor's inverse times the momentum (Cramer's rule).
  double m = 0;
  Vec3 c{0, 0, 0}, v{0, 0, 0};
  const double inv_dt = 1 / body.s.dt_s;
  for (int32_t i = 0; i < body.points; ++i) {
    if (body.inv_mass[i] <= 0) continue;
    const double mi = 1 / body.inv_mass[i];
    c = mad(c, body.at[i], mi);
    v = mad(v, sub(body.at[i], body.last[i]), mi * inv_dt);
    m += mi;
  }
  if (m <= 0) return {0, 0, 0};
  c = mul(c, 1 / m);
  v = mul(v, 1 / m);
  Vec3 l{0, 0, 0};
  double ixx = 0, iyy = 0, izz = 0, ixy = 0, ixz = 0, iyz = 0;
  for (int32_t i = 0; i < body.points; ++i) {
    if (body.inv_mass[i] <= 0) continue;
    const double mi = 1 / body.inv_mass[i];
    const Vec3 r = sub(body.at[i], c);
    const Vec3 vi = sub(mul(sub(body.at[i], body.last[i]), inv_dt), v);
    l = mad(l, cross(r, vi), mi);
    ixx += mi * (r.y * r.y + r.z * r.z);
    iyy += mi * (r.x * r.x + r.z * r.z);
    izz += mi * (r.x * r.x + r.y * r.y);
    ixy -= mi * r.x * r.y;
    ixz -= mi * r.x * r.z;
    iyz -= mi * r.y * r.z;
  }
  const double det =
      ixx * (iyy * izz - iyz * iyz) - ixy * (ixy * izz - iyz * ixz) + ixz * (ixy * iyz - iyy * ixz);
  if (!(det > 1e-12)) return {0, 0, 0};
  // The inverse of the symmetric tensor, row by row.
  const double a00 = (iyy * izz - iyz * iyz) / det, a01 = (ixz * iyz - ixy * izz) / det,
               a02 = (ixy * iyz - ixz * iyy) / det, a11 = (ixx * izz - ixz * ixz) / det,
               a12 = (ixy * ixz - ixx * iyz) / det, a22 = (ixx * iyy - ixy * ixy) / det;
  return {a00 * l.x + a01 * l.y + a02 * l.z, a01 * l.x + a11 * l.y + a12 * l.z,
          a02 * l.x + a12 * l.y + a22 * l.z};
}

}  // namespace ge::ragdoll
