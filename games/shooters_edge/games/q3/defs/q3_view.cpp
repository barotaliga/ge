// Quake III Arena's view in motion (q3_view.hpp): a blow, the dead view, and the stride and the
// run's tilt by the classic layer's stride view (classic/stride_view.hpp).
//
// ge:summary Quake III Arena's view in motion: the stride, the run's tilt, a blow's kick
// ge:keywords q3 view bob run-tilt damage-kick dead-view q3_view_motion q3_blow q3_blow_place
// ge:keywords damage-side q3_blow_bytes
// ge:skill shooter camera
// ge:test tests/shooters_edge_q3_view_test.cpp
#include "shooters_edge/games/q3/defs/q3_view.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "shooter/lens.hpp"
#include "shooters_edge/classic/stride_view.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"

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

constexpr double kTurn = 6.283185307179586;

// A pair of coordinates read off axes turned by `degrees` in their plane.
struct Pair {
  double u, v;
};
Pair spin(double u, double v, double degrees) {
  const double r = degrees * (kTurn / 360.0);
  const double c = core::libm::cos(r), s = core::libm::sin(r);
  return {u * c + v * s, v * c - u * s};
}

}  // namespace

// A unit step back along the blow's heading is seen from the view by taking the view's yaw, pitch
// and roll off it in turn; the side is what is then to the left against what is ahead, the height
// what is up against how far it lies out along the floor of the view.
Q3BlowPlace q3_blow_place(int32_t yaw_byte, int32_t pitch_byte, sh::Vec3f view) {
  if (yaw_byte == kNoWay && pitch_byte == kNoWay) return {};
  const double per_byte = 360.0 / 255.0;
  const Pair tipped = spin(-1, 0, pitch_byte * per_byte);      // ahead, up
  const Pair swung = spin(tipped.u, 0, -yaw_byte * per_byte);  // ahead, left
  const Pair unyawed = spin(swung.u, swung.v, view.y);         // ahead, left
  const Pair unpitched = spin(unyawed.u, tipped.v, -view.x);   // ahead, up
  const Pair unrolled = spin(unyawed.v, unpitched.v, view.z);  // left, up
  const double out = std::max(std::sqrt(unpitched.u * unpitched.u + unrolled.u * unrolled.u), 0.1);
  return {static_cast<float>(std::clamp(-unrolled.u / std::max(unpitched.u, 0.1), -1.0, 1.0)),
          static_cast<float>(std::clamp(unrolled.v / out, -1.0, 1.0))};
}

void q3_blow_bytes(sh::Vec3f way, int32_t& yaw_byte, int32_t& pitch_byte) {
  const sh::Vec3f toward = q3_to_angles(way);
  yaw_byte = static_cast<int32_t>(toward.y / 360.0f * 256.0f) & 255;
  pitch_byte = static_cast<int32_t>(toward.x / 360.0f * 256.0f) & 255;
}

float q3_blow_kick(int32_t damage, int32_t health) {
  const float scale = health < 40 ? 1.0f : 40.0f / float(health);
  return std::clamp(float(damage) * scale, 5.0f, 10.0f);
}

sh::Vec3f q3_blow_way(int32_t yaw_byte, int32_t pitch_byte) {
  if (yaw_byte == kNoWay && pitch_byte == kNoWay) return {};
  return sh::angle_vectors(
             {float(pitch_byte) / 255.0f * 360.0f, float(yaw_byte) / 255.0f * 360.0f, 0})
      .forward;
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
  // Its own kick tips the view toward whoever struck: against the way the blow went.
  const sh::Vec3f source = q3_blow_way(yaw_byte, pitch_byte) * -1.0f;
  const sh::ViewAxes view = sh::angle_vectors(view_angles);
  b.roll = -kick * sh::dot(source, view.right);
  b.pitch = -kick * sh::dot(source, view.forward);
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
  return ge::shooter::lens_ease(from, to, since, 0.15);
}

double q3_wet_lens(double time_s) {
  constexpr double kBreathsPerS = 0.4, kWidestDeg = 1, kTau = 6.28318530717958647692;
  return kWidestDeg * ge::core::libm::sin(time_s * kBreathsPerS * kTau);
}

}  // namespace ge::classic
