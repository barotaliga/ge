// The pace of what moves in a recording, evened out (demo_pace.hpp).
//
// ge:summary The frames round a picture kept, a thing's unevenness measured and its pace evened
// ge:keywords pace_shift pace_push pace_put pace_trim triangle-kernel arc-length unevenness
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_pace_test.cpp
#include "shooters_edge/client/demos/demo_pace.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace shooters_edge::client {

namespace {

constexpr size_t kMostKnots = 96;  // frames of one stretch looked at (a tenth of a second each way)

// One thing's stretch round the picture: a knot a frame.
struct Stretch {
  size_t n = 0;
  std::array<double, kMostKnots> t, gone, z, pitch, yaw, x, y;
};

double turned(double from, double to) {  // the short way round, degrees
  return std::remainder(to - from, 360.0);
}

// The knot at or before `at` in the first `n` of `v` (never the last one).
size_t knot(const std::array<double, kMostKnots>& v, size_t n, double at) {
  const auto end = v.begin() + static_cast<std::ptrdiff_t>(n);
  const auto after = std::upper_bound(v.begin(), end, at);
  const auto i = static_cast<size_t>(std::max<std::ptrdiff_t>(after - v.begin() - 1, 0));
  return std::min(i, n - 2);
}

double between(double a, double b, double f) { return a + (b - a) * f; }

// `v` over the knots' other column `over`, straight between them.
double line(const std::array<double, kMostKnots>& over, const std::array<double, kMostKnots>& v,
            size_t n, double at) {
  const size_t i = knot(over, n, at);
  const double span = over[i + 1] - over[i];
  return between(v[i], v[i + 1], span > 0 ? std::clamp((at - over[i]) / span, 0.0, 1.0) : 1.0);
}

// The mean of `v` round `at`, weighed by a triangle `h` wide each way. Exact: over each piece
// where both are straight their product is a parabola, which Simpson's rule sums whole.
double evened(const Stretch& s, const std::array<double, kMostKnots>& v, double at, double h) {
  double sum = 0;
  const auto piece = [&](double a, double b, double va, double vb) {
    if (!(b > a)) return;
    const auto weigh = [&](double t) { return h - std::fabs(t - at); };
    sum += (b - a) / 6 * (va * weigh(a) + 2 * (va + vb) * weigh((a + b) / 2) + vb * weigh(b));
  };
  for (size_t i = knot(s.t, s.n, at - h); i + 1 < s.n && s.t[i] < at + h; i++) {
    const double span = s.t[i + 1] - s.t[i];
    if (!(span > 0)) continue;
    const double a = std::max(s.t[i], at - h), b = std::min(s.t[i + 1], at + h);
    const auto value = [&](double t) { return between(v[i], v[i + 1], (t - s.t[i]) / span); };
    if (a < at && at < b) {
      piece(a, at, value(a), value(at));
      piece(at, b, value(at), value(b));
    } else {
      piece(a, b, value(a), value(b));
    }
  }
  return sum / (h * h);
}

// The stretch of spot `n` round `time`; false when it stands still or none runs through it.
bool stretch_of(const DemoPace& p, size_t n, double time, Stretch& s) {
  const auto spot = [&](size_t i) -> const PaceSpot* {
    const PaceFrame& f = p.frames[i];
    return n < f.spots.size() && f.spots[n].here ? &f.spots[n] : nullptr;
  };
  const auto after = std::upper_bound(p.frames.begin(), p.frames.end(), time,
                                      [](double at, const PaceFrame& f) { return at < f.time; });
  const auto next = static_cast<size_t>(after - p.frames.begin());
  if (next == 0 || next == p.frames.size()) return false;
  if (spot(next) == nullptr || !spot(next)->joined || spot(next - 1) == nullptr) return false;
  size_t first = next - 1, last = next;
  while (first > 0 && spot(first)->joined && spot(first - 1) != nullptr &&
         p.frames[first].time > time - kPaceLook)
    first--;
  while (last + 1 < p.frames.size() && spot(last + 1) != nullptr && spot(last + 1)->joined &&
         p.frames[last].time < time + kPaceLook)
    last++;
  if (spot(first)->moves == spot(last)->moves || last - first + 1 > kMostKnots) return false;
  s.n = last - first + 1;
  const PaceSpot& from = *spot(first);
  for (size_t i = 0; i < s.n; i++) {
    const PaceSpot& at = *spot(first + i);
    s.t[i] = p.frames[first + i].time;
    s.x[i] = double{at.at.x} - double{from.at.x};
    s.y[i] = double{at.at.y} - double{from.at.y};
    s.z[i] = double{at.at.z} - double{from.at.z};
    if (i == 0) {
      s.gone[0] = s.pitch[0] = s.yaw[0] = 0;
      continue;
    }
    const double dx = s.x[i] - s.x[i - 1], dy = s.y[i] - s.y[i - 1];
    s.gone[i] = s.gone[i - 1] + std::sqrt(dx * dx + dy * dy);
    const PaceSpot& was = *spot(first + i - 1);
    s.pitch[i] = s.pitch[i - 1] + turned(double{was.angles.x}, double{at.angles.x});
    s.yaw[i] = s.yaw[i - 1] + turned(double{was.angles.y}, double{at.angles.y});
  }
  return true;
}

// How uneven `v` comes over the stretch round `time`: its knots' distance from the line through
// their neighbours, the nearest counting most, as time at the pace it goes, s.
double unevenness(const Stretch& s, const std::array<double, kMostKnots>& v, double time) {
  double off = 0, weight = 0, way = 0;
  for (size_t i = 0; i < s.n; i++) {
    if (i > 0) way += std::fabs(v[i] - v[i - 1]);
    const double w = kPaceLook - std::fabs(s.t[i] - time);
    if (w <= 0) continue;
    weight += w;
    if (i == 0 || i + 1 == s.n || !(s.t[i + 1] > s.t[i - 1])) continue;
    const double f = (s.t[i] - s.t[i - 1]) / (s.t[i + 1] - s.t[i - 1]);
    off += w * std::fabs(v[i] - between(v[i - 1], v[i + 1], f));
  }
  const double span = s.t[s.n - 1] - s.t[0];
  if (!(weight > 0) || !(span > 0)) return 0;
  return off / weight / std::max(way / span, kPaceLeastSpeed);
}

}  // namespace

void pace_clear(DemoPace& p) {
  for (PaceFrame& f : p.frames) p.spare.push_back(std::move(f));
  p.frames.clear();
}

void pace_drop_after(DemoPace& p, double time) {
  while (!p.frames.empty() && p.frames.back().time > time) {
    p.spare.push_back(std::move(p.frames.back()));
    p.frames.pop_back();
  }
}

void pace_trim(DemoPace& p, double time) {
  // One frame past the look stays: the stretch runs up to it.
  while (p.frames.size() > 1 && p.frames[1].time < time - kPaceLook) {
    p.spare.push_back(std::move(p.frames.front()));
    p.frames.pop_front();
  }
}

void pace_push(DemoPace& p, double time, size_t spots) {
  PaceFrame f;
  if (!p.spare.empty()) {
    f = std::move(p.spare.back());
    p.spare.pop_back();
  }
  f.time = time;
  f.spots.assign(spots, PaceSpot{});
  p.frames.push_back(std::move(f));
}

void pace_put(DemoPace& p, size_t n, const sh::Vec3f& at, const sh::Vec3f& angles, bool joined) {
  PaceSpot& s = p.frames.back().spots[n];
  s = PaceSpot{at, angles, 0, true, false};
  if (!joined || p.frames.size() < 2) return;
  const std::vector<PaceSpot>& before = p.frames[p.frames.size() - 2].spots;
  if (n >= before.size() || !before[n].here) return;
  const PaceSpot& was = before[n];
  s.joined = true;
  const bool moved = was.at.x != at.x || was.at.y != at.y || was.at.z != at.z ||
                     was.angles.x != angles.x || was.angles.y != angles.y;
  s.moves = was.moves + (moved ? 1 : 0);
}

PaceShift pace_shift(const DemoPace& p, size_t n, double time) {
  PaceShift out;
  Stretch s;
  if (!stretch_of(p, n, time, s)) return out;
  const double span = (s.t[s.n - 1] - s.t[0]) / static_cast<double>(s.n - 1);
  // Fewer frames are evened less, down to none at `sparse`.
  const double dense = std::clamp((p.sparse - span) / (0.2 * p.sparse), 0.0, 1.0);
  if (!(dense > 0)) return out;
  // Whoever goes nowhere over the plan (a lift, a fall straight down) is judged by his height.
  const double level = s.gone[s.n - 1], up = std::fabs(s.z[s.n - 1] - s.z[0]);
  const double rough = unevenness(s, level >= up ? s.gone : s.z, time);
  const double h = std::min({std::clamp((rough - kPaceEven) * kPaceGain, 0.0, kPaceMost) * dense,
                             time - s.t[0], s.t[s.n - 1] - time});
  if (h < 1e-4) return out;
  out.reach = h;
  const double gone = evened(s, s.gone, time, h);
  out.at.x = static_cast<float>(line(s.gone, s.x, s.n, gone) - line(s.t, s.x, s.n, time));
  out.at.y = static_cast<float>(line(s.gone, s.y, s.n, gone) - line(s.t, s.y, s.n, time));
  out.at.z = static_cast<float>(evened(s, s.z, time, h) - line(s.t, s.z, s.n, time));
  out.angles.x = static_cast<float>(evened(s, s.pitch, time, h) - line(s.t, s.pitch, s.n, time));
  out.angles.y = static_cast<float>(evened(s, s.yaw, time, h) - line(s.t, s.yaw, s.n, time));
  return out;
}

}  // namespace shooters_edge::client
