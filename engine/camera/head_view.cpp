// The head's view: a death camera eased onto a head, level or turning with it.
//
// ge:summary A death camera: the eye eased onto a head (bone or gib), level or turning with it
// ge:keywords camera death deathcam head gib ragdoll head-view tumble upright ease nlerp
// ge:skill camera
// ge:test tests/camera_head_view_test.cpp
#include "camera/head_view.hpp"

#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::camera {

namespace {

Vec3 add(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 sub(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 mul(const Vec3& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(const Vec3& a, const Vec3& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
double length(const Vec3& a) { return core::hypot3(a.x, a.y, a.z); }
Vec3 unit(const Vec3& a, const Vec3& fallback) {
  const double n = length(a);
  return n > 1e-12 ? mul(a, 1 / n) : fallback;
}

// The smootherstep ease of `t` in 0..1.
double ease(double t) {
  t = core::clamp(t, 0, 1);
  return t * t * t * (t * (t * 6 - 15) + 10);
}

// `d` held to within `pitch_max` of the level about `up` (both unit).
Vec3 hold_pitch(const Vec3& d, const Vec3& up, double pitch_max) {
  const double lim = core::libm::sin(pitch_max);
  const double h = dot(d, up);
  if (h <= lim && h >= -lim) return d;
  const Vec3 flat = sub(d, mul(up, h));
  const double fl = length(flat);
  if (fl < 1e-9) return d;  // straight up or down: nothing to say which way
  const double hh = h > 0 ? lim : -lim;
  const double c = std::sqrt(1 - hh * hh);
  return add(mul(flat, c / fl), mul(up, hh));
}

}  // namespace

HeadView start_head_view(const Vec3& eye, const Vec3& forward, const Vec3& up) {
  HeadView v;
  v.start.eye = eye;
  v.start.forward = unit(forward, Vec3{0, 0, 1});
  // Up at right angles to forward.
  v.start.up = unit(sub(up, mul(v.start.forward, dot(up, v.start.forward))), Vec3{0, 1, 0});
  v.forward = v.start.forward;
  return v;
}

Quat turn_between(const Quat& from, const Quat& to) {
  Quat q = core::multiply(to, Quat{-from.x, -from.y, -from.z, from.w});
  return core::normalize(q);
}

HeadAxes step_head_view(HeadView& v, double dt_s, HeadLook look, const Vec3& head_eye,
                        const Quat& head_turn, const Vec3& look_at, const Vec3& world_up,
                        const HeadViewSettings& s) {
  v.t_s += dt_s;
  const double e = s.ease_s > 0 ? ease(v.t_s / s.ease_s) : 1.0;
  HeadAxes out;
  out.eye = add(v.start.eye, mul(sub(head_eye, v.start.eye), e));
  const Vec3 up = unit(world_up, Vec3{0, 1, 0});
  if (look == kHeadTurns) {
    // The short way round, then a normalised lerp from no turn to the head's.
    Quat t = head_turn;
    if (t.w < 0) t = Quat{-t.x, -t.y, -t.z, -t.w};
    Quat q{t.x * e, t.y * e, t.z * e, 1 + (t.w - 1) * e};
    core::normalize(q);
    out.forward = core::rotate(q, v.start.forward);
    out.up = core::rotate(q, v.start.up);
    v.forward = out.forward;
    return out;
  }
  // Upright: a follower toward look_at, held off the poles, no roll.
  const Vec3 to = sub(look_at, out.eye);
  Vec3 want = length(to) > s.near ? mul(to, 1 / length(to)) : v.forward;
  want = hold_pitch(want, up, s.pitch_max);
  const double k = core::clamp(s.turn_rate * dt_s, 0, 1);
  v.forward = hold_pitch(unit(add(v.forward, mul(sub(want, v.forward), k)), want), up, s.pitch_max);
  out.forward = v.forward;
  const Vec3 right = cross(out.forward, up);
  const double rl = length(right);
  out.up = rl > 1e-9 ? unit(cross(mul(right, 1 / rl), out.forward), up) : v.start.up;
  // During the ease the roll the death view had fades out.
  if (e < 1) out.up = unit(add(mul(v.start.up, 1 - e), mul(out.up, e)), out.up);
  out.up = unit(sub(out.up, mul(out.forward, dot(out.up, out.forward))), up);
  return out;
}

}  // namespace ge::camera
