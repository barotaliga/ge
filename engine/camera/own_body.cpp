// The own body's eye: the head carried on the neck and the nod joint as the look tips.
//
// ge:summary The own body's eye placed by the look's pitch on a neck and a nod joint
// ge:keywords camera own-body neck nod eye-pivot own_body_eye
// ge:skill camera
// ge:test tests/camera_own_body_test.cpp
#include "camera/own_body.hpp"

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::camera {

namespace libm = core::libm;

namespace {

// (f, u) turned by `a` in the forward/up plane, up positive.
void turn(double a, double f, double u, double& out_f, double& out_u) {
  const double c = libm::cos(a), s = libm::sin(a);
  out_f = f * c - u * s;
  out_u = f * s + u * c;
}

}  // namespace

void own_body_eye_plane(const OwnBody& b, double pitch, double& ahead, double& up) {
  const double c = core::clamp(pitch, -b.down_most, b.up_most);
  // Every point from the eyes looking level; the neck's base and the nod joint stay put on the
  // body.
  const double n_f = -b.neck_behind_m, n_u = -b.neck_below_m;
  const double j_f = -b.nod_behind_m, j_u = -b.nod_below_m;
  double neck_f = 0, neck_u = 0, head_f = 0, head_u = 0;
  turn(c * b.neck_share, j_f - n_f, j_u - n_u, neck_f, neck_u);
  turn(c, -j_f, -j_u, head_f, head_u);
  ahead = b.eyes_ahead_m + n_f + neck_f + head_f;
  up = n_u + neck_u + head_u;
}

Vec3 own_body_eye(const OwnBody& b, double yaw, double pitch) {
  double ahead = 0, up = 0;
  own_body_eye_plane(b, pitch, ahead, up);
  return Vec3{libm::sin(yaw) * ahead, up, libm::cos(yaw) * ahead};
}

void place_own_body_eye(const OwnBody& b, Pose& pose) {
  const Vec3 d = own_body_eye(b, pose.yaw, pose.pitch);
  pose.eye = Vec3{pose.eye.x + d.x, pose.eye.y + d.y, pose.eye.z + d.z};
}

}  // namespace ge::camera
