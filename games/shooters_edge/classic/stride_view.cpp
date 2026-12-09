// The stride view any classic game can draw (stride_view.hpp).
//
// ge:summary The stride view: the stride clock, the bob, the run's tilt, the held weapon's sway
// ge:keywords stride-view stride-clock view-bob run-tilt gun-sway
// ge:skill classic camera
// ge:test tests/classic_stride_view_test.cpp
#include "shooters_edge/classic/stride_view.hpp"

#include <algorithm>

#include "core/libm/libm.hpp"

namespace ge::classic {
namespace {

namespace sh = ge::shooter;

constexpr double kHalfTurn = 3.14159265358979323846;
constexpr float kMostLift = 6, kLeastBobSpeed = 200, kCrouchedBob = 3, kStillSpeed = 5;
constexpr double kRunRate = 0.4, kCrouchRate = 0.5, kWalkRate = 0.3;  // steps a millisecond

// The share of the step the counter is into, 0 at a foot's fall and 1 at its middle.
double step_share(int32_t cycle) {
  const double s = ge::core::libm::sin(double(cycle & 127) / 127.0 * kHalfTurn);
  return s < 0 ? -s : s;
}

// One foot's side: +1, and -1 on the other.
float foot(int32_t cycle) { return (cycle & 128) != 0 ? -1.0f : 1.0f; }

}  // namespace

void StrideClock::step(double ms, float floor_speed, bool on_ground, bool crouched, bool walking) {
  if (!on_ground) return;  // in the air or the water the clock waits
  if (floor_speed < kStillSpeed) {
    place = 0;
    return;
  }
  const double rate = crouched ? kCrouchRate : walking ? kWalkRate : kRunRate;
  place += rate * std::max(ms, 0.0);
  while (place >= 256) place -= 256;
}

StrideMotion stride_motion(const StrideIn& in, const StrideFeel& feel, StrideMotion start) {
  StrideMotion m = start;
  const sh::ViewAxes view = sh::angle_vectors(in.view_angles);
  m.angles.x += sh::dot(in.velocity, view.forward) * feel.run_pitch;
  m.angles.z += sh::dot(in.velocity, view.right) * feel.run_roll;

  const double share = step_share(in.cycle);
  const float floor_speed = sh::length({in.velocity.x, in.velocity.y, 0});
  const float shown = std::max(floor_speed, kLeastBobSpeed) * float(share);
  const float crouched = in.crouched ? kCrouchedBob : 1.0f;
  m.angles.x += shown * feel.bob_pitch * crouched;
  m.angles.z += foot(in.cycle) * shown * feel.bob_roll * crouched;
  m.lift = std::min(float(share) * floor_speed * feel.bob_up, kMostLift);
  return m;
}

std::array<float, 3> stride_gun_sway(float floor_speed, int32_t cycle, int32_t now_ms) {
  const float stride = floor_speed * float(step_share(cycle));
  const float side = foot(cycle) * stride;
  const float drift =
      (floor_speed + 40.0f) * float(ge::core::libm::sin(double(now_ms) * 0.001)) * 0.01f;
  return {stride * 0.005f + drift, side * 0.01f + drift, side * 0.005f + drift};
}

}  // namespace ge::classic
