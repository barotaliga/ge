// A box swept into a box, by the slab test: the fraction a moving box enters a still one at and
// the face it meets (q2_map.hpp), shared by the server's trace and the client's prediction.
//
// ge:summary A moving box swept into a still box: the fraction and the face's normal
// ge:keywords q2 sweep-box slab-test box-trace started-inside
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#include <algorithm>
#include <utility>

#include "shooters_edge/games/q2/server/q2_map.hpp"

namespace shooters_edge::server {

float sweep_box(sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f lo,
                sh::Vec3f hi, sh::Vec3f& normal) {
  // The point's path against the box grown by the moving one.
  const float a[3] = {start.x, start.y, start.z}, b[3] = {end.x, end.y, end.z};
  const float l[3] = {lo.x - maxs.x, lo.y - maxs.y, lo.z - maxs.z};
  const float h[3] = {hi.x - mins.x, hi.y - mins.y, hi.z - mins.z};
  // Started inside (a monster stepped into him, or his snap to the eighth-unit grid put him a
  // fraction in): only a move that ends inside too is held; one out of it is free, else the two
  // stay locked together for good (base1: the script frozen beside a soldier for minutes).
  bool start_in = true, end_in = true;
  for (int k = 0; k < 3; k++) {
    start_in = start_in && a[k] > l[k] && a[k] < h[k];
    end_in = end_in && b[k] > l[k] && b[k] < h[k];
  }
  if (start_in) {
    normal = {};
    return end_in ? 0.0f : -1.0f;
  }
  // (From below any start: a box touching a face and moving into it meets that face at 0 with
  // its normal; started at 0, the face was never taken, and a zero normal held him there for good,
  // falling in place beside a corpse on base2.)
  float t0 = -1e30f, t1 = 1;
  int axis = -1;
  float side = 0;
  for (int k = 0; k < 3; k++) {
    const float d = b[k] - a[k];
    if (d == 0) {
      if (a[k] <= l[k] || a[k] >= h[k]) return -1;
      continue;
    }
    float near = (l[k] - a[k]) / d, far = (h[k] - a[k]) / d;
    float face = -1;
    if (near > far) {
      std::swap(near, far);
      face = 1;
    }
    if (near > t0) {
      t0 = near;
      axis = k;
      side = face;
    }
    t1 = std::min(t1, far);
    if (t0 >= t1) return -1;
  }
  if (!(t0 > 0)) t0 = 0;    // (and no -0 from a face touched)
  if (t0 >= t1) return -1;  // touching and moving off it
  normal = {};
  if (axis == 0) normal.x = side;
  if (axis == 1) normal.y = side;
  if (axis == 2) normal.z = side;
  return t0;
}

}  // namespace shooters_edge::server
