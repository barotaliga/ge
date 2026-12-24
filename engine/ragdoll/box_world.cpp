// The box world's sweep: the floor's plane and each grown box by the slab test, the nearest hit
// taken, the ball stopped a hair short along the way it came.
//
// ge:summary The box world's ball sweep: the floor plane and grown boxes by the slab test
// ge:keywords ragdoll box-world sweep_boxes slab aabb floor
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#include "ragdoll/box_world.hpp"

#include <cmath>

namespace ge::ragdoll {

namespace {

// How far short of a surface a stopped ball is left, in the world's units.
constexpr double kHair = 1e-6;

}  // namespace

Contact sweep_boxes(void* ctx, const Vec3& from, const Vec3& to, double radius) {
  const BoxWorld& w = *static_cast<const BoxWorld*>(ctx);
  const double d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
  const double o[3] = {from.x, from.y, from.z};
  double best = 2;
  Vec3 normal{0, 1, 0};
  // The floor.
  if (d[1] < 0 && to.y < radius) {
    const double t = from.y > radius ? (radius - from.y) / d[1] : 0;
    best = t, normal = {0, 1, 0};
  }
  for (int32_t b = 0; b < w.boxes; ++b) {
    const double lo[3] = {w.box[b].lo.x - radius, w.box[b].lo.y - radius, w.box[b].lo.z - radius};
    const double hi[3] = {w.box[b].hi.x + radius, w.box[b].hi.y + radius, w.box[b].hi.z + radius};
    double enter = 0, leave = 1;
    int32_t axis = -1;
    double sign = 0;
    bool miss = false;
    for (int32_t k = 0; k < 3 && !miss; ++k) {
      if (d[k] == 0) {
        miss = o[k] < lo[k] || o[k] > hi[k];
        continue;
      }
      double t0 = (lo[k] - o[k]) / d[k], t1 = (hi[k] - o[k]) / d[k];
      double s = -1;
      if (t0 > t1) {
        const double x = t0;
        t0 = t1, t1 = x, s = 1;
      }
      if (t0 > enter) enter = t0, axis = k, sign = s;
      leave = t1 < leave ? t1 : leave;
      miss = enter > leave;
    }
    // A ball already inside is pushed out along the shallowest face.
    if (!miss && axis < 0) {
      double depth = o[0] - lo[0];
      axis = 0;
      sign = -1;
      for (int32_t k = 0; k < 3; ++k) {
        if (o[k] - lo[k] < depth) depth = o[k] - lo[k], axis = k, sign = -1;
        if (hi[k] - o[k] < depth) depth = hi[k] - o[k], axis = k, sign = 1;
      }
      Contact c;
      c.hit = true;
      c.at = from;
      double* p[3] = {&c.at.x, &c.at.y, &c.at.z};
      *p[axis] = sign > 0 ? hi[axis] + kHair : lo[axis] - kHair;
      c.normal = {axis == 0 ? sign : 0, axis == 1 ? sign : 0, axis == 2 ? sign : 0};
      return c;
    }
    if (!miss && enter < best) {
      best = enter;
      normal = {axis == 0 ? sign : 0, axis == 1 ? sign : 0, axis == 2 ? sign : 0};
    }
  }
  Contact c;
  if (best > 1) return c;
  c.hit = true;
  const double len2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
  const double back = len2 > 0 ? kHair / std::sqrt(len2) : 0;
  const double t = best - back > 0 ? best - back : 0;
  c.at = {from.x + d[0] * t, from.y + d[1] * t, from.z + d[2] * t};
  // A ball starting under the floor is lifted onto it.
  if (normal.y > 0 && c.at.y < radius && best == 0 && from.y < radius) c.at.y = radius;
  c.normal = normal;
  return c;
}

}  // namespace ge::ragdoll
