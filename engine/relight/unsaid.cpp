// Both ways in one corner's terms: the paint and the field's light there, each a mean over the
// tiles round it.
//
// ge:summary Defines unsaid_light and held_gain: a corner's light kept between its paint and past it
// ge:keywords relight unsaid_light held_gain ratio smoothstep least most
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/unsaid.hpp"

#include <algorithm>
#include <cstddef>

#include "core/libm/libm.hpp"

namespace ge::relight {

namespace {

constexpr double kSky = 0.1;  // the share of open sky at which the sky's own light rules
// The most light a corner takes for its paint, `kFloor` + `kMost` times it; what goes past that
// counts by its `kPast` power, so a strong lamp still tells.
constexpr double kFloor = 0.02, kMost = 1.6, kPast = 0.15;

double lum(const std::array<double, 3>& c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

double step(double from, double to, double x) {
  const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
  return t * t * (3 - 2 * t);
}

}  // namespace

std::vector<std::array<float, 3>> unsaid_light(const Painted& at, std::span<const float> open_sky) {
  std::vector<std::array<float, 3>> out(at.weigh.size(), {0, 0, 0});
  for (size_t n = 0; n < out.size(); n++) {
    const double goal = lum(at.want[n]), have = lum(at.ours[n]);
    if (at.weigh[n] <= 0 || goal <= have) continue;
    const double lost = (1 - have / goal) * (open_sky.empty() ? 1 : 1 - step(0, kSky, open_sky[n]));
    for (size_t k = 0; k < 3; k++)
      out[n][k] = static_cast<float>(at.want[n][k] / at.weigh[n] * lost);
  }
  return out;
}

std::vector<float> held_gain(const Painted& at, std::span<const float> sky_lit) {
  std::vector<float> out(at.weigh.size(), 1);
  for (size_t n = 0; n < out.size(); n++) {
    if (at.weigh[n] <= 0) continue;
    const double have = lum(at.ours[n]) / at.weigh[n];
    const double most = kFloor + kMost * lum(at.want[n]) / at.weigh[n];
    if (have <= most) continue;
    const double held = core::libm::pow(have / most, kPast - 1);
    const double sky = sky_lit.empty() ? 0 : std::min(double{sky_lit[n]} / have, 1.0);
    out[n] = static_cast<float>(held + (1 - held) * sky);
  }
  return out;
}

}  // namespace ge::relight
