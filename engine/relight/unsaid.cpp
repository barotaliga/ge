// The room about a corner is what lies within a few metres of it, whichever way its faces turn, so
// a lamp's own shade in a lit room is never taken for light that went missing.
//
// ge:summary Defines unsaid_light: a coarse grid of painted against lamp light, read smoothly
// ge:keywords relight unsaid_light grid trilinear room ratio smoothstep
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/unsaid.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>

namespace ge::relight {

namespace {

constexpr double kRoom = 3.0;  // m: the grid's cell; a corner reads the eight about it
// The room's light over its paint: all of what lacks is brought at the first, nothing at the
// second.
constexpr double kDark = 0.12, kLit = 0.3;
constexpr double kSky = 0.1;  // the share of open sky at which the sky's own light rules

double lum(const std::array<double, 3>& c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

double step(double from, double to, double x) {
  const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
  return t * t * (3 - 2 * t);
}

struct Room {
  double want = 0, ours = 0;
};

// f(cell, share) for the eight cells about `p`.
template <class F>
void each_cell(const float p[3], const F& f) {
  std::array<int, 3> at{};
  std::array<double, 3> part{};
  for (size_t k = 0; k < 3; k++) {
    const double x = double{p[k]} / kRoom;
    at[k] = static_cast<int>(std::floor(x));
    part[k] = x - at[k];
  }
  for (int c = 0; c < 8; c++) {
    std::array<int, 3> cell = at;
    double share = 1;
    for (size_t k = 0; k < 3; k++) {
      const bool next = ((c >> k) & 1) != 0;
      cell[k] += next ? 1 : 0;
      share *= next ? part[k] : 1 - part[k];
    }
    if (share > 0) f(cell, share);
  }
}

}  // namespace

std::vector<std::array<float, 3>> unsaid_light(std::span<const Node> nodes, const Painted& at,
                                               std::span<const float> open_sky) {
  std::map<std::array<int, 3>, Room> rooms;
  for (size_t n = 0; n < nodes.size(); n++) {
    if (at.weigh[n] <= 0) continue;
    each_cell(nodes[n].p, [&](const std::array<int, 3>& cell, double share) {
      Room& r = rooms[cell];
      r.want += lum(at.want[n]) * share;
      r.ours += lum(at.ours[n]) * share;
    });
  }
  std::vector<std::array<float, 3>> out(nodes.size(), {0, 0, 0});
  for (size_t n = 0; n < nodes.size(); n++) {
    if (at.weigh[n] <= 0) continue;
    const double goal = lum(at.want[n]), have = lum(at.ours[n]);
    if (goal <= have) continue;
    Room about;
    each_cell(nodes[n].p, [&](const std::array<int, 3>& cell, double share) {
      const Room& r = rooms[cell];
      about.want += r.want * share;
      about.ours += r.ours * share;
    });
    const double lost = (1 - step(kDark, kLit, about.ours / std::max(about.want, 1e-9))) *
                        (open_sky.empty() ? 1 : 1 - step(0, kSky, open_sky[n]));
    for (size_t k = 0; k < 3; k++)
      out[n][k] = static_cast<float>(at.want[n][k] / at.weigh[n] * (1 - have / goal) * lost);
  }
  return out;
}

}  // namespace ge::relight
