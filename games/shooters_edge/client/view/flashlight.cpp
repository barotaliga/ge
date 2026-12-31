// The chest flashlight's motion and its sense of the dark (flashlight.hpp).
//
// ge:summary Defines step_flashlight, flashlight_dark: the chest lamp's spring, sway and switch
// ge:keywords flashlight r_flashlight chest-lamp beam dark hysteresis inertia sway stride landing
// ge:skill shooter render
// ge:test tests/shooters_edge_flashlight_test.cpp
#include "shooters_edge/client/view/flashlight.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace shooters_edge::client {

namespace {

using std::numbers::pi;

// Where it hangs from the eye, m.
constexpr double kUnderM = 0.27, kRightM = 0.14, kAheadM = 0.12;
constexpr double kMeetM = 6;  // its beam's middle meets the line of sight this far ahead, m

// The spring at an inertia of 1: how fast it answers, Hz, and its damping (a little past the mark).
constexpr double kAnswerHz = 2.4, kDamping = 0.75;
constexpr double kMostBehind = 24 * pi / 180;

constexpr double kStandingMps = 0.4, kRunMps = 7;  // slower he stands, faster his swing is whole
constexpr double kWalkHz = 0.85, kRunHz = 1.45;    // two steps
constexpr double kSwayYaw = 2.4 * pi / 180, kSwayPitch = 1.5 * pi / 180;
constexpr double kSwayM = 0.025, kBobM = 0.018;
constexpr double kBreathHz = 0.24, kBreath = 0.3 * pi / 180;
constexpr double kStrideS = 0.12, kClimbS = 0.03;  // half-lives
constexpr double kFallingMps = 2.5;                // off the ground, not down a stair

// The landing: how far a hard one tips the lamp down, and the spring it comes back on.
constexpr ge::camera::Poles kDip{.f_hz = 2.2, .zeta = 0.45, .r = 0};
constexpr double kDipPerMps = 0.075;  // rad/s of tip for each m/s he fell at
constexpr double kDipMostFall = 14;

constexpr double kCutM = 2;     // further in one frame: carried there
constexpr double kLongS = 0.4;  // a frame this long has nothing to follow from

constexpr double kAskEveryS = 0.04;
constexpr double kDarkForS = 0.3, kLitForS = 0.7;
constexpr double kLookAside = 28 * pi / 180, kLookUp = 16 * pi / 180;
constexpr double kRiseS = 0.1, kFallS = 0.35;  // to come on, to go out

double smooth(double x) {
  x = std::clamp(x, 0.0, 1.0);
  return x * x * (3 - 2 * x);
}

// The follower held within kMostBehind of `target` (for an angle, the short way round).
void keep_near(ge::camera::Follower& f, double target) {
  const double behind = std::remainder(target - f.y, 2 * pi);
  if (std::abs(behind) > kMostBehind) f.y = target - std::copysign(kMostBehind, behind);
}

void turn(ge::camera::Follower& f, double inertia, double target, double dt) {
  if (inertia <= 0) {
    ge::camera::settle(f, target);
    return;
  }
  ge::camera::follow_angle(f, {.f_hz = kAnswerHz / inertia, .zeta = kDamping, .r = 0}, target, dt);
  keep_near(f, target);
}

}  // namespace

bool flashlight_asks(const Flashlight& f, const FlashlightSet& set, const FlashlightIn& in) {
  return set.mode == 1 && in.worn &&
         (f.asked_t < 0 || in.t < f.asked_t || in.t - f.asked_t >= kAskEveryS);
}

void flashlight_look(const Flashlight& f, const FlashlightIn& in, double dir[3]) {
  // Three columns by three rows, taken so that two after one another lie far apart.
  const int k = f.looked * 4 % Flashlight::kLooks;
  const int aside = k % 3 - 1, up = k / 3 - 1;
  const double heading = in.heading + aside * kLookAside;
  const double pitch = std::clamp(in.pitch + up * kLookUp, -0.49 * pi, 0.49 * pi);
  dir[0] = std::sin(heading) * std::cos(pitch);
  dir[1] = std::sin(pitch);
  dir[2] = std::cos(heading) * std::cos(pitch);
}

void flashlight_dark(Flashlight& f, double light, double t) {
  const double since = f.asked_t < 0 || t < f.asked_t ? 0 : std::min(t - f.asked_t, 2 * kAskEveryS);
  f.asked_t = t;
  f.seen[f.looked % Flashlight::kLooks] = light;
  f.looked = f.looked + 1 == 2 * Flashlight::kLooks ? Flashlight::kLooks : f.looked + 1;
  if (f.looked < Flashlight::kLooks) return;
  double sorted[Flashlight::kLooks];
  std::copy_n(f.seen, Flashlight::kLooks, sorted);
  std::nth_element(sorted, sorted + Flashlight::kLooks / 2, sorted + Flashlight::kLooks);
  const double most = sorted[Flashlight::kLooks / 2];
  const bool other = f.on ? most > kFlashlightLit : most < kFlashlightDark;
  f.wait = other ? f.wait + since : 0;
  if (other && f.wait >= (f.on ? kLitForS : kDarkForS)) {
    f.on = !f.on;
    f.wait = 0;
  }
}

FlashlightBeam step_flashlight(Flashlight& f, const FlashlightSet& set, const FlashlightIn& in) {
  FlashlightBeam out;
  if (!in.worn || set.mode <= 0) {
    f = {};
    return out;
  }
  double dt = in.t - f.t;
  double moved = 0;
  for (int k = 0; k < 3; ++k) moved += (in.eye[k] - f.eye[k]) * (in.eye[k] - f.eye[k]);
  if (!f.known || dt < 0 || dt > kLongS || moved > kCutM * kCutM) {
    ge::camera::settle(f.heading, in.heading);
    ge::camera::settle(f.pitch, in.pitch);
    ge::camera::settle(f.dip, 0);
    f.stride = {};
    f.climb = f.fell = 0;
    for (int k = 0; k < 3; ++k) f.eye[k] = in.eye[k];
    f.known = true;
    dt = 0;
  }
  f.t = in.t;

  const bool lit = set.mode >= 2 || f.on;
  if (dt > 0)
    f.level = std::clamp(f.level + dt / (lit ? kRiseS : -kFallS), 0.0, 1.0);
  else if (set.mode >= 2)  // always on: nothing to come on from
    f.level = 1;

  if (dt > 0) {
    turn(f.heading, set.inertia, in.heading, dt);
    turn(f.pitch, set.inertia, in.pitch, dt);
    const double speed = std::hypot(in.eye[0] - f.eye[0], in.eye[2] - f.eye[2]) / dt;
    f.climb = ge::camera::damp(f.climb, (in.eye[1] - f.eye[1]) / dt, kClimbS, dt);
    const bool aloft = std::abs(f.climb) > kFallingMps;
    const double run = std::clamp((speed - kStandingMps) / (kRunMps - kStandingMps), 0.0, 1.0);
    ge::camera::spring_to(f.stride, aloft ? 0 : std::sqrt(run), kStrideS, dt);
    if (run > 0) f.phase += 2 * pi * (kWalkHz + (kRunHz - kWalkHz) * run) * dt;
    f.phase = std::fmod(f.phase, 2 * pi);
    if (f.climb < -kFallingMps) {
      f.fell = std::max(f.fell, -f.climb);
    } else if (f.fell > 0) {
      ge::camera::kick(f.dip,
                       -kDipPerMps * 2 * pi * kDip.f_hz * std::min(f.fell, kDipMostFall) / 4);
      f.fell = 0;
    }
    ge::camera::follow(f.dip, kDip, 0, dt);
    for (int k = 0; k < 3; ++k) f.eye[k] = in.eye[k];
  }
  out.level = smooth(f.level);

  const double swing = set.movement * std::clamp(f.stride.x, 0.0, 1.2);
  const double still = set.movement * (1 - std::clamp(f.stride.x, 0.0, 1.0));
  const double side = std::sin(f.phase), step = std::cos(2 * f.phase);
  const double breath = std::sin(2 * pi * kBreathHz * in.t);
  const double sin_h = std::sin(in.heading), cos_h = std::cos(in.heading);
  const double right = kRightM + swing * kSwayM * side;
  const double under = kUnderM - swing * kBobM * step;
  // The body's right is a quarter turn clockwise of the way it faces.
  out.pos[0] = in.eye[0] + kAheadM * sin_h + right * cos_h;
  out.pos[1] = in.eye[1] - under;
  out.pos[2] = in.eye[2] + kAheadM * cos_h - right * sin_h;

  const double heading = f.heading.y - std::atan(kRightM / kMeetM) + swing * kSwayYaw * side;
  const double pitch =
      std::clamp(f.pitch.y + std::atan(kUnderM / kMeetM) + swing * kSwayPitch * step +
                     still * kBreath * breath + set.movement * f.dip.y,
                 -0.49 * pi, 0.49 * pi);
  out.dir[0] = std::sin(heading) * std::cos(pitch);
  out.dir[1] = std::sin(pitch);
  out.dir[2] = std::cos(heading) * std::cos(pitch);
  return out;
}

}  // namespace shooters_edge::client
