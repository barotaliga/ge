// The jolt's blasts, tips and landings: the falloff, the springs kicked to a height, the soft
// limit, the rumble's envelope.
//
// ge:summary The jolt stepped: blasts by distance, the head's tip and the landing's dip on springs
// ge:keywords camera jolt blast falloff envelope spring kick peak tanh rumble
// ge:skill camera
// ge:test tests/camera_jolt_test.cpp
#include "camera/jolt.hpp"

#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::camera {

namespace libm = core::libm;
using core::Vec3;

namespace {

// The velocity that takes a spring at rest to a height of 1 before it swings back: the peak of
// v e^(-zwt) sin(ct) / c, c = w sqrt(1 - z^2), is v / w times e^(-z a / sqrt(1 - z^2)) with
// a = acos z; critically damped and over it, v / (w e).
double speed_to_height(const Poles& p) {
  const double w = core::kTau * p.f_hz;
  if (p.zeta >= 1) return w * libm::exp(1.0);
  const double c = std::sqrt(1 - p.zeta * p.zeta);
  return w * libm::exp(p.zeta * libm::atan2(c, p.zeta) / c);
}

// The head thrown along `dir` (world) by `share` of the row's most.
void throw_head(const JoltRow& row, JoltState& st, Vec3 dir, double share, double look_yaw) {
  const double len = core::hypot3(dir.x, dir.y, dir.z);
  if (len <= 0 || share <= 0) return;
  const double sy = libm::sin(look_yaw), cy = libm::cos(look_yaw);
  const double right = (dir.x * cy - dir.z * sy) / len;
  const double fwd = (dir.x * sy + dir.z * cy) / len;
  const double v = share * speed_to_height(row.tip_poles);
  kick(st.tip_right, right * v);
  kick(st.tip_back, -fwd * v);
}

}  // namespace

JoltState make_jolt(uint32_t seed) {
  JoltState st;
  st.waves = make_waves(seed);
  return st;
}

void settle_jolt(JoltState& st) {
  st.blast_count = 0;
  settle(st.tip_back, 0);
  settle(st.tip_right, 0);
  settle(st.dip, 0);
}

void jolt_blast(JoltState& st, const JoltBlast& b) {
  if (b.size <= 0 || b.reach_m <= 0 || b.length_s <= 0) return;
  int at = st.blast_count;
  if (at == kMaxJoltBlasts) {
    at = 0;
    const auto left = [&](int i) { return st.blasts[i].blast.length_s - st.blasts[i].age; };
    for (int i = 1; i < kMaxJoltBlasts; ++i) {
      if (left(i) < left(at)) at = i;
    }
  } else {
    ++st.blast_count;
  }
  st.blasts[at] = JoltState::Felt{b, -1};
}

void jolt_blow(const JoltRow& row, JoltState& st, Vec3 dir, double size, double look_yaw) {
  if (row.blow_most > 0) throw_head(row, st, dir, size / row.blow_most, look_yaw);
}

void jolt_landing(const JoltRow& row, JoltState& st, double fall_mps) {
  const double span = row.land_full_mps - row.land_from_mps;
  if (fall_mps <= row.land_from_mps || span <= 0) return;
  const double share = core::clamp((fall_mps - row.land_from_mps) / span, 0.0, 2.0);
  kick(st.dip, share * speed_to_height(row.dip_poles));
}

double jolt_felt(const JoltBlast& b, Vec3 eye) {
  const double d = core::hypot3(eye.x - b.at.x, eye.y - b.at.y, eye.z - b.at.z);
  if (d >= b.reach_m) return 0;
  const double near = 1 - d / b.reach_m;
  return b.size * near * near;
}

ShakeOut step_jolt(const JoltRow& row, JoltState& st, Vec3 eye, double look_yaw, double dt,
                   double scale) {
  st.t += dt;
  // The blasts: the push on the first frame, then the rumble, the ended ones dropped.
  double energy = 0;
  int kept = 0;
  for (int i = 0; i < st.blast_count; ++i) {
    JoltState::Felt f = st.blasts[i];
    const JoltBlast& b = f.blast;
    const double felt = jolt_felt(b, eye);
    if (f.age < 0) {
      f.age = 0;
      const Vec3 away{eye.x - b.at.x, eye.y - b.at.y, eye.z - b.at.z};
      throw_head(row, st, away, row.blast_push * felt, look_yaw);
    }
    f.age += dt;
    if (f.age >= b.length_s) continue;
    const double fade = 1 - f.age / b.length_s;
    const double now = felt * core::smoothstep(0, row.rise_s, f.age) * fade * fade;
    energy += now * now;
    st.blasts[kept++] = f;
  }
  st.blast_count = kept;
  const double back = libm::tanh(follow(st.tip_back, row.tip_poles, 0.0, dt));
  const double right = libm::tanh(follow(st.tip_right, row.tip_poles, 0.0, dt));
  const double dip = libm::tanh(follow(st.dip, row.dip_poles, 0.0, dt));

  ShakeOut o;
  if (scale <= 0) return o;
  if (energy > 0) o = waves_at(row.rumble, st.waves, st.t, libm::tanh(std::sqrt(energy)));
  o.pitch += row.tip_pitch * back - row.nod * dip;
  o.roll += row.tip_roll * right;
  o.right += row.shift_m * right;
  o.forward -= row.shift_m * back;
  o.up -= row.dip_m * dip;
  o.yaw *= scale;
  o.pitch *= scale;
  o.roll *= scale;
  o.right *= scale;
  o.up *= scale;
  o.forward *= scale;
  return o;
}

}  // namespace ge::camera
