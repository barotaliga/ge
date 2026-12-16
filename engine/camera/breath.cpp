// The breathing head: the effort's rise and two-part fall, the breath's waveform, the eye's move.
//
// ge:summary The breath stepped from the body's speed and its offset on the eye
// ge:keywords camera breath effort recovery waveform gasp step_breath
// ge:skill camera
// ge:test tests/camera_breath_test.cpp
#include "camera/breath.hpp"

#include <cstdint>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::camera {

namespace libm = core::libm;

namespace {

// The share of the way a first-order lag of time constant `tau` goes in `dt`.
double lag(double dt, double tau) { return tau > 0 ? 1 - libm::exp(-dt / tau) : 1; }

}  // namespace

void step_breath(const BreathRow& r, BreathState& st, double speed, bool grounded, bool jumped,
                 double dt) {
  if (dt <= 0) return;
  const double span = r.run_mps - r.walk_mps;
  const double work = span > 0 ? core::clamp((speed - r.walk_mps) / span, 0, 1) : 0;
  double fast = st.effort - st.slow;
  if (grounded && work > st.effort) {
    // Climbing: both parts move toward the work in their shares.
    const double k = lag(dt, r.rise_s);
    fast += (work * r.fall_fast_share - fast) * k;
    st.slow += (work * (1 - r.fall_fast_share) - st.slow) * k;
  } else if (grounded) {
    // Falling toward the work: the quick part fast, the slow part slowly, never under the work.
    fast += (work * r.fall_fast_share - fast) * lag(dt, r.fall_fast_s);
    st.slow += (work * (1 - r.fall_fast_share) - st.slow) * lag(dt, r.fall_slow_s);
  }
  if (jumped) fast += r.jump_effort;
  fast = core::clamp(fast, 0, 1);
  st.slow = core::clamp(st.slow, 0, 1);
  st.effort = core::clamp(fast + st.slow, 0, 1);
  const double e = st.effort;
  st.heart_bpm = core::lerp(r.heart_rest, r.heart_most, e);
  // A breath's size is set as it starts, so a breath never grows or shrinks halfway.
  const double rate = core::lerp(r.rate_rest, r.rate_most, e);
  st.phase += rate / 60 * dt;
  if (st.phase >= 1) {
    st.phase -= static_cast<double>(static_cast<int64_t>(st.phase));
    st.depth = core::lerp(1, r.depth_most, e);
  }
  st.volume = breath_volume(r, e, st.phase);
}

double breath_volume(const BreathRow& r, double effort, double phase) {
  const double in = core::lerp(r.inhale_rest, r.inhale_most, effort);
  if (phase < in) return 0.5 - 0.5 * libm::cos(core::kPi * phase / in);
  // The exhale: passive at rest, done by 80% of its time and then a pause; filling it at the
  // hardest.
  const double out = (phase - in) / (1 - in) / core::lerp(0.8, 1, effort);
  if (out >= 1) return 0;
  return 0.5 + 0.5 * libm::cos(core::kPi * out);
}

BreathOffset breath_offset(const BreathRow& r, const BreathState& st, double scale) {
  const double gasp = 1 + r.gasp_gain * core::smoothstep(r.gasp_from, 1, st.effort);
  const double k = st.volume * st.depth * gasp * scale;
  return BreathOffset{r.lift_m * k, r.back_m * k, r.tip * k};
}

void place_breath(const BreathOffset& off, Pose& pose) {
  pose.eye = Vec3{pose.eye.x - libm::sin(pose.yaw) * off.back, pose.eye.y + off.up,
                  pose.eye.z - libm::cos(pose.yaw) * off.back};
  pose.pitch += off.tip;
}

}  // namespace ge::camera
