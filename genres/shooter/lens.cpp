// A lens a player looks through (lens.hpp).
//
// ge:summary A scope's, binoculars' or the zoom key's lens as data: its views, steps, ease, drift
// ge:keywords lens scope binoculars zoom lens_fov lens_slow lens_ease lens_drift
// ge:skill shooter
// ge:test tests/shooter_lens_test.cpp
#include "shooter/lens.hpp"

#include <algorithm>

#include "core/libm/libm.hpp"

namespace ge::shooter {

double lens_fov(const Lens& lens, int step) {
  const int last = std::max(lens.steps, 1) - 1;
  const int at = std::clamp(step, 0, last);
  if (at == 0) return lens.widest;
  if (at == last) return lens.narrowest;
  return lens.widest *
         core::libm::pow(lens.narrowest / lens.widest, static_cast<double>(at) / last);
}

int lens_step(const Lens& lens, int step, int by) {
  return std::clamp(step + by, 0, std::max(lens.steps, 1) - 1);
}

double lens_slow(double fov, double own) { return fov / (own > 0 ? own : 90); }

double lens_ease(double from, double to, double since, double over_s) {
  if (since < 0 || since >= over_s) return to;
  return from + (to - from) * (since / over_s);
}

LensDrift lens_drift(const Lens& lens, double t) {
  if (lens.drift <= 0 || lens.drift_s <= 0) return {};
  // Up and down goes at a rate no whole number of sways across ever meets, so the figure never
  // closes; a second, quicker sway across keeps it from reading as a swing.
  constexpr double kTau = 6.28318530717958647692, kDown = 1.618033988749895, kQuick = 2.7;
  const double turn = kTau * t / lens.drift_s;
  return {.pitch = 0.6 * lens.drift * core::libm::sin(turn * kDown),
          .yaw = lens.drift * (0.8 * core::libm::sin(turn) + 0.2 * core::libm::sin(turn * kQuick))};
}

}  // namespace ge::shooter
