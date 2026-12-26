// The trauma shake's decay and its waves.
//
// ge:summary The trauma shake's decay and its smooth per-axis waves
// ge:keywords camera shake trauma wave sines phases
// ge:skill camera
// ge:test tests/camera_shake_test.cpp
#include "camera/shake.hpp"

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"

namespace ge::camera {

namespace libm = core::libm;

namespace {
// The waves' frequencies as shares of the top one: incommensurate, so the sum never repeats in
// a way the eye picks up.
constexpr double kShare[3] = {1.0, 0.6823, 0.4171};
constexpr double kWeight[3] = {0.5, 0.3, 0.2};
}  // namespace

Waves make_waves(uint32_t seed) {
  core::Rng rng = core::make_rng(seed);
  Waves w;
  for (Wave& a : w.axis) {
    for (double& p : a.phase) p = core::next(rng) * core::kTau;
  }
  return w;
}

double wave(const Wave& w, double t_s, double freq_hz) {
  double v = 0;
  for (int i = 0; i < 3; ++i) {
    v += kWeight[i] * libm::sin(core::kTau * freq_hz * kShare[i] * t_s + w.phase[i]);
  }
  return v;
}

ShakeOut waves_at(const ShakeRow& row, const Waves& w, double t_s, double k) {
  const double f = row.freq_hz;
  ShakeOut o;
  o.yaw = row.yaw * k * wave(w.axis[0], t_s, f);
  o.pitch = row.pitch * k * wave(w.axis[1], t_s, f);
  o.roll = row.roll * k * wave(w.axis[2], t_s, f);
  o.right = row.offset_m * k * wave(w.axis[3], t_s, f);
  o.up = row.offset_m * k * wave(w.axis[4], t_s, f);
  o.forward = row.offset_m * k * wave(w.axis[5], t_s, f);
  return o;
}

void place_shake(const ShakeOut& sh, Pose& p) {
  const double cy = libm::cos(p.yaw), sy = libm::sin(p.yaw);
  const Vec3 f = look_forward(p.yaw, p.pitch);
  p.eye.x += cy * sh.right + f.x * sh.forward;
  p.eye.y += sh.up + f.y * sh.forward;
  p.eye.z += -sy * sh.right + f.z * sh.forward;
  p.yaw += sh.yaw;
  p.pitch = core::clamp(p.pitch + sh.pitch, -1.55, 1.55);
  p.roll += sh.roll;
}

ShakeState make_shake(uint32_t seed) {
  ShakeState s;
  s.waves = make_waves(seed);
  return s;
}

void add_trauma(ShakeState& s, double amount) {
  s.trauma = core::clamp(s.trauma + amount, 0.0, 1.0);
}

ShakeOut shake_at(const ShakeRow& row, ShakeState& s, double dt, double scale) {
  s.t += dt;
  s.trauma = core::clamp(s.trauma - row.decay_per_s * dt, 0.0, 1.0);
  if (s.trauma <= 0 || scale <= 0) return ShakeOut{};
  return waves_at(row, s.waves, s.t, libm::pow(s.trauma, row.exponent) * scale);
}

}  // namespace ge::camera
