// Quake III Arena's view in motion (q3_view.hpp): a blow, the dead view, and the stride and the
// run's tilt by the classic layer's stride view (classic/stride_view.hpp).
//
// ge:summary Quake III Arena's view in motion: the stride, the run's tilt, a blow's kick
// ge:keywords q3 view bob run-tilt damage-kick dead-view q3_view_motion q3_blow
// ge:skill shooter camera
// ge:test tests/shooters_edge_q3_view_test.cpp
#include "shooters_edge/q3/defs/q3_view.hpp"

#include <algorithm>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/stride_view.hpp"

namespace ge::classic {
namespace {

namespace sh = ge::shooter;

constexpr int32_t kOutMs = 100, kBackMs = 400;
constexpr float kDeadRoll = 40, kDeadPitch = -15;
constexpr int32_t kNoWay = 255;

// How much of a blow's kick shows `since` ms after it.
float blow_share(int32_t since) {
  if (since < 0) return 0;
  if (since < kOutMs) return float(since) / float(kOutMs);
  return std::max(0.0f, 1.0f - float(since - kOutMs) / float(kBackMs));
}

}  // namespace

float q3_blow_kick(int32_t damage, int32_t health) {
  const float scale = health < 40 ? 1.0f : 40.0f / float(health);
  return std::clamp(float(damage) * scale, 5.0f, 10.0f);
}

Q3ViewKick q3_blow(int32_t yaw_byte, int32_t pitch_byte, int32_t damage, int32_t health,
                   sh::Vec3f view_angles, int32_t now_ms) {
  const float kick = q3_blow_kick(damage, health);
  Q3ViewKick b;
  b.at_ms = now_ms;
  if (yaw_byte == kNoWay && pitch_byte == kNoWay) {
    b.pitch = -kick;
    return b;
  }
  // The bytes give the way toward whoever struck; the blow pushes the other way.
  const sh::Vec3f push =
      sh::angle_vectors({float(pitch_byte) / 255.0f * 360.0f, float(yaw_byte) / 255.0f * 360.0f, 0})
          .forward *
      -1.0f;
  const sh::ViewAxes view = sh::angle_vectors(view_angles);
  b.roll = -kick * sh::dot(push, view.right);
  b.pitch = -kick * sh::dot(push, view.forward);
  return b;
}

Q3ViewMotion q3_view_motion(const Q3ViewIn& in, const Q3ViewFeel& feel) {
  Q3ViewMotion m;
  if (in.dead) {
    m.angles = sh::Vec3f{kDeadPitch, in.dead_yaw, kDeadRoll} - in.view_angles;
    return m;
  }
  if (in.blow.at_ms != 0) {
    const float share = blow_share(in.now_ms - in.blow.at_ms);
    m.angles.x += share * in.blow.pitch;
    m.angles.z += share * in.blow.roll;
  }
  StrideIn stride;
  stride.velocity = in.velocity;
  stride.view_angles = in.view_angles;
  stride.cycle = in.bob_cycle;
  stride.crouched = in.crouched;
  const StrideMotion walked = stride_motion(stride,
                                            {.run_pitch = feel.run_pitch,
                                             .run_roll = feel.run_roll,
                                             .bob_up = feel.bob_up,
                                             .bob_pitch = feel.bob_pitch,
                                             .bob_roll = feel.bob_roll},
                                            {.angles = m.angles, .lift = 0});
  m.angles = walked.angles;
  m.lift = walked.lift;
  return m;
}

double q3_zoom_lens(double from, double to, double since) {
  constexpr double kEaseS = 0.15;
  if (since < 0 || since >= kEaseS) return to;
  return from + (to - from) * (since / kEaseS);
}

double q3_wet_lens(double time_s) {
  constexpr double kBreathsPerS = 0.4, kWidestDeg = 1, kTau = 6.28318530717958647692;
  return kWidestDeg * ge::core::libm::sin(time_s * kBreathsPerS * kTau);
}

}  // namespace ge::classic
