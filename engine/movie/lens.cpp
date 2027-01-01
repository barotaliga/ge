// The film's lens (lens.hpp).
//
// ge:summary Turned field of view, the lens that takes in everyone, the blur of an open aperture
// ge:keywords movie lens fov upright wide_enough lens_blur aperture
// ge:skill movie camera
// ge:test tests/movie_upright_test.cpp
#include "movie/lens.hpp"

#include <algorithm>
#include <cmath>

#include "camera/pose.hpp"
#include "capture/phone.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::movie {
namespace {

constexpr double kGate = 0.015 * 24;  // render/dof.hpp's kDofWidest of the picture, mm
constexpr double kBody = 0.5;         // to either side of someone's middle, m

}  // namespace

double fov_y_across(const Script& s, double across) {
  const double fov = camera::fov_y_of(std::min(across, 170.0) * core::kPi / 180);
  return s.upright ? capture::turned_fov_y(fov) : fov;
}

InLens seen_by(const camera::Pose& pose, const Vec3& at) {
  const double s = core::libm::sin(pose.yaw), k = core::libm::cos(pose.yaw);
  const double flat = core::libm::cos(pose.pitch);
  const Vec3 d{at.x - pose.eye.x, at.y - pose.eye.y, at.z - pose.eye.z};
  return {d.x * k - d.z * s, d.x * s * flat + d.y * core::libm::sin(pose.pitch) + d.z * k * flat};
}

double tan_half_for(const camera::Pose& pose, const std::vector<Vec3>& points, double unit_m) {
  double most = 0;
  for (const Vec3& p : points) {
    const InLens is = seen_by(pose, p);
    most = std::max(most, (std::fabs(is.side) + kBody / unit_m) / std::max(1.0, is.deep));
  }
  return most * capture::kTurned / (1 - 2 * capture::kCovered.side);
}

double lens_blur(const Lens& lens, double unit_m, double sensor_mm) {
  if (lens.aperture <= 0 || lens.focus <= 0) return 0;
  const double focus = std::max(lens.focus * unit_m * 1000, lens.mm * 1.5);
  const double circle = lens.mm * lens.mm / lens.aperture / (focus - lens.mm);
  return std::min(circle / (kGate * sensor_mm / 24), 4.0);
}

}  // namespace ge::movie
