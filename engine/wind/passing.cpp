// The air a passing body moves: the shove, the wake, the paths kept.
//
// ge:summary The air a passing body moves: definitions
// ge:keywords wind wake passing-body drag entrainment potential-flow turbulence
// ge:skill water
// ge:test tests/wind_passing_test.cpp
#include "wind/passing.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/noise.hpp"

namespace ge::wind {

namespace {

constexpr double kPi = 3.141592653589793;
constexpr double kRootPi = 1.7724538509055161;
constexpr double kTakesIn = 0.25;  // how fast a wake widens, of its own speed on the axis
constexpr double kStepGap = 0.25;  // m between two kept places of a path
constexpr double kStepTime = 0.1;  // s: or this long, so a slow body's path follows it
constexpr double kJump = 3;        // a body this many times farther on than it could be has jumped
constexpr double kFelt = 2.2;      // widths off the axis a wake is felt to
constexpr double kShoveFelt = 8;   // radii off the body its shove is felt to
constexpr double kRough = 0.45;    // the eddies' swing, of the wake's speed there

double dot3(const double a[3], const double b[3]) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

int step_at(const PassingPath& p, int back) {  // `back` kept places before the newest
  return (p.head - back + kPassingSteps) % kPassingSteps;
}

// A point's offset from a tall body's middle, its height past the body's straight part.
void off_body(const Body& body, double off[3]) {
  const double past = std::max(std::fabs(off[1]) - body.half_height, 0.0);
  off[1] = off[1] < 0 ? -past : past;
}

// An eddy's push at `turns` of its turning over, -1..1.
double eddy(double turns, double row) { return 2 * core::value_noise(turns, 0, 1, row) - 1; }

void add_shove(const PassingPath& p, const double at[3], double t, double out[3]) {
  const PassingPath::Step& s = p.steps[static_cast<size_t>(p.head)];
  double off[3];
  for (int k = 0; k < 3; k++) off[k] = at[k] - (s.at[k] + s.v[k] * (t - s.t));
  off_body(p.body, off);
  const double r = std::sqrt(dot3(off, off));
  const double size = p.body.radius;
  if (r > kShoveFelt * size) return;
  // Round a moving ball: half of (R / r)^3 of its speed, thrice its part toward the point less
  // itself. Round a moving post: (R / r)^2, twice that part less itself, felt about as far as the
  // post is tall.
  const double q = size / std::max(r, size), h = p.body.half_height;
  const double fade = 1 - core::smooth(std::clamp(r / size - kShoveFelt + 1, 0.0, 1.0));
  const double ball = 0.5 * q * q * q * fade;
  const double post = h > 0 ? q * q * h / std::sqrt(h * h + r * r) * fade : 0;
  const double toward = r > 1e-6 ? dot3(s.v, off) / (r * r) : 0;
  for (int k = 0; k < 3; k++)
    out[k] += (3 * ball + 2 * post) * toward * off[k] - (ball + post) * s.v[k];
}

void add_wake(const PassingPath& p, const double at[3], double t, double out[3]) {
  double best = 0, way[3] = {0, 0, 0}, turns = 0;
  for (int i = 0; i + 1 < p.count; i++) {
    const PassingPath::Step& b = p.steps[static_cast<size_t>(step_at(p, i))];
    const PassingPath::Step& a = p.steps[static_cast<size_t>(step_at(p, i + 1))];
    double go[3], to[3];
    for (int k = 0; k < 3; k++) go[k] = b.at[k] - a.at[k], to[k] = at[k] - a.at[k];
    const double len2 = dot3(go, go);
    if (len2 < 1e-9) continue;
    // Past either end the neighbour's stretch has it; past the path's own ends nobody has been.
    const double f = dot3(to, go) / len2;
    const double u = std::clamp(f, 0.0, 1.0);
    if ((i == 0 && f > 1) || (i + 2 == p.count && f < 0)) continue;
    double off[3];
    for (int k = 0; k < 3; k++) off[k] = to[k] - go[k] * u;
    off_body(p.body, off);
    const double age = t - (a.t + (b.t - a.t) * u);
    const double speed = std::sqrt(len2) / std::max(b.t - a.t, 1e-6);
    if (age < 0 || age > kPassingLife) continue;
    const Wake w = wake_behind(p.body, speed * age);
    const double r2 = dot3(off, off) / (w.width * w.width);
    if (r2 > kFelt * kFelt) continue;
    const double edge = core::libm::exp(-kFelt * kFelt);
    const double air = speed * w.share * (core::libm::exp(-r2) - edge) * (1 - age / kPassingLife);
    if (std::fabs(air) <= std::fabs(best)) continue;
    best = air;
    for (int k = 0; k < 3; k++) way[k] = go[k] / std::sqrt(len2);
    turns = core::libm::log(w.width / p.body.radius) / kTakesIn;
  }
  if (best == 0) return;
  // An eddy as wide as the wake turns over in the time the wake takes to grow by its own width's
  // share, so its clock is the logarithm of the width: quick at first, then ever slower.
  const double seed = static_cast<double>(p.id % 4096u) * 3;
  const double along = best * (1 + kRough * eddy(turns, seed));
  const double side = best * kRough * eddy(turns, seed + 1);
  const double lift = best * kRough * 0.6 * eddy(turns, seed + 2);
  const double flat = std::sqrt(way[0] * way[0] + way[2] * way[2]);
  const double sx = flat > 1e-6 ? way[2] / flat : 1, sz = flat > 1e-6 ? -way[0] / flat : 0;
  out[0] += way[0] * along + sx * side;
  out[1] += way[1] * along + lift;
  out[2] += way[2] * along + sz * side;
}

}  // namespace

Wake wake_behind(const Body& body, double way) {
  // The push stays the same: share * (pi w^2 + 2 sqrt(pi) w h) = drag / 2 (the bell's own area
  // across, a tall body's drawn out by its height), and dw / dway = kTakesIn * share. So
  // pi w^3 / 3 + sqrt(pi) h w^2 grows by kTakesIn * drag / 2 a metre: solved for w from above.
  const double h = body.half_height, w0 = body.radius;
  const double drag = std::fabs(body.drag_m2);
  const auto held = [h](double w) { return w * w * (kPi * w / 3 + kRootPi * h); };
  const double grown = kTakesIn * 0.5 * drag * std::max(way, 0.0);
  const double want = held(w0) + grown;
  double w = w0 + core::libm::cbrt(3 * grown / kPi);
  for (int i = 0; i < 4; i++) w -= (held(w) - want) / (w * (kPi * w + 2 * kRootPi * h));
  Wake out;
  out.width = w;
  out.share = 0.5 * body.drag_m2 / (w * (kPi * w + 2 * kRootPi * h));
  return out;
}

void pass_body(PassingAir& air, uint32_t id, const Body& body, const double at[3],
               const double v[3], double t) {
  PassingPath* p = nullptr;
  for (PassingPath& have : air.paths)
    if (have.id == id && !have.over) p = &have;
  const double speed = std::sqrt(dot3(v, v));
  if (p != nullptr) {
    const PassingPath::Step& was = p->steps[static_cast<size_t>(p->head)];
    double gone2 = 0;
    for (int k = 0; k < 3; k++) gone2 += (at[k] - was.at[k]) * (at[k] - was.at[k]);
    const double could = std::max(speed, std::sqrt(dot3(was.v, was.v))) * std::max(t - was.t, 0.0);
    if (t < was.t || std::sqrt(gone2) > kJump * could + 0.5) {
      p->over = true;
      p = nullptr;
    }
  }
  if (p == nullptr) {
    air.paths.push_back({});
    p = &air.paths.back();
    p->id = id;
  }
  p->body = body;
  // The newest place moves with the body until it is far enough from the one before to be kept.
  bool keep = p->count < 2;
  if (!keep) {
    const PassingPath::Step& before = p->steps[static_cast<size_t>(step_at(*p, 1))];
    double gone2 = 0;
    for (int k = 0; k < 3; k++) gone2 += (at[k] - before.at[k]) * (at[k] - before.at[k]);
    const double gap = std::max(kStepGap, speed * kStepTime);
    keep = gone2 > gap * gap;
  }
  if (keep) {
    p->head = p->count == 0 ? 0 : (p->head + 1) % kPassingSteps;
    p->count = std::min(p->count + 1, kPassingSteps);
  }
  PassingPath::Step& s = p->steps[static_cast<size_t>(p->head)];
  for (int k = 0; k < 3; k++) s.at[k] = at[k], s.v[k] = v[k];
  s.t = t;
}

void settle(PassingAir& air, double t) {
  for (PassingPath& p : air.paths) {
    while (p.count > 0 &&
           (t - p.steps[static_cast<size_t>(step_at(p, p.count - 1))].t > kPassingLife ||
            p.steps[static_cast<size_t>(p.head)].t > t))
      p.count--;
    if (p.count == 0) continue;
    double way = 0;
    for (int i = 0; i < p.count; i++) {
      const PassingPath::Step& s = p.steps[static_cast<size_t>(step_at(p, i))];
      way = std::max(way, std::sqrt(dot3(s.v, s.v)) * (t - s.t));
      for (int k = 0; k < 3; k++) {
        p.lo[k] = i == 0 ? s.at[k] : std::min(p.lo[k], s.at[k]);
        p.hi[k] = i == 0 ? s.at[k] : std::max(p.hi[k], s.at[k]);
      }
    }
    const double felt =
        std::max(kFelt * wake_behind(p.body, way).width, kShoveFelt * p.body.radius);
    for (int k = 0; k < 3; k++) {
      p.lo[k] -= felt + (k == 1 ? p.body.half_height : 0);
      p.hi[k] += felt + (k == 1 ? p.body.half_height : 0);
    }
  }
  std::erase_if(air.paths, [](const PassingPath& p) { return p.count == 0; });
}

Air passing_at(const PassingAir& air, double x, double y, double z, double t) {
  const double at[3] = {x, y, z};
  double sum[3] = {0, 0, 0};
  for (const PassingPath& p : air.paths) {
    if (x < p.lo[0] || y < p.lo[1] || z < p.lo[2] || x > p.hi[0] || y > p.hi[1] || z > p.hi[2])
      continue;
    // Its shove goes with it: a body not passed for a moment has none.
    if (!p.over && t - p.steps[static_cast<size_t>(p.head)].t < 0.05) add_shove(p, at, t, sum);
    add_wake(p, at, t, sum);
  }
  Air out;
  const double speed = std::sqrt(dot3(sum, sum));
  if (speed < kPassingLeast) return out;
  out.x = sum[0], out.y = sum[1], out.z = sum[2];
  out.speed = speed;
  return out;
}

}  // namespace ge::wind
