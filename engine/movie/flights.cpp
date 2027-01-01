// Projectiles' ways worked out (flights.hpp).
//
// ge:summary bent, homing, tossed, shot_in: a projectile's way; the swing of a lively camera
// ge:keywords movie projectile flight spline catmull-rom pursuit turning-circle swing waves
// ge:skill movie
// ge:test tests/movie_flights_test.cpp
#include "movie/flights.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::movie {
namespace {

namespace libm = core::libm;

constexpr double kStep = 8;      // between two points of a bent way, units
constexpr double kWidest = 220;  // the circle a homing shot turns in, at most, units
constexpr double kLongest = 30;  // it gives up after so long, s

Vec3 add(const Vec3& a, const Vec3& b, double k = 1) {
  return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k};
}
double size(const Vec3& v) { return core::hypot3(v.x, v.y, v.z); }
double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 unit(const Vec3& v) {
  const double n = size(v);
  return n > 1e-9 ? Vec3{v.x / n, v.y / n, v.z / n} : Vec3{0, 0, 0};
}

// Between b and c of four points, each knot as far on as the root of the gap (no loops, no cusps).
Vec3 curve(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, double w) {
  const auto gap = [](const Vec3& p, const Vec3& q) {
    return std::max(1e-3, std::sqrt(size(add(q, p, -1))));
  };
  const double t1 = gap(a, b), t2 = t1 + gap(b, c), t3 = t2 + gap(c, d);
  const double t = core::lerp(t1, t2, w);
  const auto between = [&](const Vec3& p, const Vec3& q, double from, double to) {
    return add(p, add(q, p, -1), (t - from) / (to - from));
  };
  const Vec3 ab = between(a, b, 0, t1), bc = between(b, c, t1, t2), cd = between(c, d, t2, t3);
  return between(between(ab, bc, 0, t2), between(bc, cd, t1, t3), t1, t2);
}

void lay_on(Flight& f, const Vec3& to, double speed) {
  const double far = size(add(to, f.way.back(), -1));
  if (far < 1e-6) return;
  f.seconds += far / speed;
  f.way.push_back(to);
  f.when.push_back(f.seconds);
}

bool same(std::string_view a, std::string_view b) {
  const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
  return std::ranges::equal(a, b, {}, low, low);
}

}  // namespace

Vec3 Flight::at(double s) const {
  if (way.empty()) return {0, 0, 0};
  return along(way, when, s);
}

Vec3 Flight::heading(double s) const {
  if (way.size() < 2) return {0, 0, 1};
  // Over a moment of it, so what it bounces off is leant into.
  const double half = std::min(0.03, seconds / 2);
  const double m = core::clamp(s, half, seconds - half);
  const Vec3 ahead = unit(add(at(m + half), at(m - half), -1));
  return size(ahead) > 0 ? ahead : unit(add(way.back(), way.front(), -1));
}

Vec3 Flight::vel(double s) const {
  if (s < 0 || s >= seconds || way.size() < 2) return {0, 0, 0};
  constexpr double kD = 1.0 / 120;
  const double a = std::max(0.0, s - kD), b = std::min(seconds, s + kD);
  return add({0, 0, 0}, add(at(b), at(a), -1), 1 / std::max(1e-9, b - a));
}

double Flight::length() const {
  double sum = 0;
  for (size_t i = 1; i < way.size(); i++) sum += size(add(way[i], way[i - 1], -1));
  return sum;
}

Flight bent(const std::vector<Vec3>& points, double speed) {
  Flight f;
  f.way = {points.front()};
  f.when = {0};
  const size_t n = points.size();
  for (size_t i = 0; i + 1 < n; i++) {
    const Vec3 &b = points[i], &c = points[i + 1];
    if (n == 2) {
      lay_on(f, c, speed);
      break;
    }
    // Before the first and after the last it would go on as it came.
    const Vec3 a = i > 0 ? points[i - 1] : add(b, add(c, b, -1), -1);
    const Vec3 d = i + 2 < n ? points[i + 2] : add(c, add(c, b, -1));
    const int steps = std::max(1, static_cast<int>(std::ceil(size(add(c, b, -1)) / kStep)));
    for (int k = 1; k <= steps; k++)
      lay_on(f, k < steps ? curve(a, b, c, d, double(k) / steps) : c, speed);
  }
  return f;
}

Flight homing(const std::vector<Vec3>& points, double speed,
              const std::function<Vec3(double)>& target) {
  // The way through the marks bends on toward whom it is after.
  std::vector<Vec3> first = points;
  first.push_back(target(0));
  Flight f = bent(first, speed);
  if (points.size() > 1) {
    const double left = [&] {
      size_t i = 0;
      const Vec3& last = points.back();
      while (i + 1 < f.way.size() && size(add(f.way[i], last, -1)) > 1e-6) i++;
      f.way.resize(i + 1);
      f.when.resize(i + 1);
      return f.when.back();
    }();
    f.seconds = left;
  } else {
    f.way.resize(1), f.when.resize(1);
    f.seconds = 0;
  }
  Vec3 dir = f.way.size() > 1 ? unit(add(f.way.back(), f.way[f.way.size() - 2], -1))
                              : unit(add(first.back(), f.way.back(), -1));
  const double step = kStep / speed;
  const double began = f.seconds;
  for (int i = 0; began + i * step < kLongest; i++) {
    const double flew = began + i * step;
    const Vec3 is = f.way.back(), to = add(target(flew), is, -1);
    const double far = size(to);
    if (far <= kStep) {
      lay_on(f, target(flew + far / speed), speed);
      break;
    }
    // It turns in a circle that still reaches them: half as far as they are, at most.
    const Vec3 want = unit(to);
    const double off = libm::acos(core::clamp(dot(dir, want), -1, 1));
    const double most = kStep / std::min(kWidest, far / 2);
    if (off <= most) {
      dir = want;
    } else {
      Vec3 side = unit(add(want, dir, -dot(dir, want)));
      if (size(side) < 0.5) side = unit(Vec3{dir.z, 0, -dir.x});
      if (size(side) < 0.5) side = {1, 0, 0};
      dir = unit(add(add({0, 0, 0}, dir, libm::cos(most)), side, libm::sin(most)));
    }
    lay_on(f, add(is, dir, kStep), speed);
  }
  return f;
}

Flight tossed(const Move& move) {
  constexpr int kPieces = 48;
  Flight f;
  f.seconds = move.seconds;
  for (int i = 0; i <= kPieces; i++) {
    f.when.push_back(move.seconds * i / kPieces);
    f.way.push_back(moved(move, f.when.back()));
  }
  return f;
}

bool shot_in(const Footage& footage, std::string_view kind, int by, double at_s, Flight& out,
             std::string& wrong) {
  const FootageFlight* best = nullptr;
  double outside = 1e9, edge = 1e9;
  constexpr double kNear = 3;  // farther off in time, another one was meant, s
  for (const FootageFlight& x : footage.flights) {
    if (x.frames.size() < 2 || (by >= 0 && x.by != by) || (!kind.empty() && !same(kind, x.what)))
      continue;
    const double a = x.frames.front().at_s, b = x.frames.back().at_s;
    const double off = std::max({0.0, a - at_s, at_s - b});
    const double end = std::min(std::fabs(at_s - a), std::fabs(at_s - b));
    if (off > kNear || off > outside || (off == outside && end >= edge)) continue;
    best = &x, outside = off, edge = end;
  }
  if (best) {
    out.start = best->frames.front().at_s;
    for (const FootageFlight::At& k : best->frames) {
      if (!out.when.empty() && k.at_s - out.start <= out.when.back()) continue;
      out.when.push_back(k.at_s - out.start);
      out.way.push_back(k.pos);
    }
    out.seconds = out.when.back();
    return out.way.size() > 1;
  }
  if (footage.flights.empty()) {
    wrong = "this game tells of nothing shot in its recordings";
    return false;
  }
  wrong = "nothing like that was in the air within 3 seconds of then";
  int named = 0;
  for (const FootageFlight& x : footage.flights) {
    if (x.frames.size() < 2 || std::fabs(x.frames.front().at_s - at_s) > 10 || ++named > 6)
      continue;
    const double s = x.frames.front().at_s;
    char text[96];
    std::snprintf(text, sizeof text, "%s%s at %d:%05.2f", named > 1 ? ", " : "; there is ",
                  x.what.c_str(), static_cast<int>(s / 60), s - 60 * std::floor(s / 60));
    wrong += text;
    if (x.by >= 0 && size_t(x.by) < footage.players.size())
      wrong += " by " + footage.players[size_t(x.by)].name;
  }
  return false;
}

double flown(const Plan& plan, const Flight& f, double t) {
  if (f.stretch < 0) return plan.since(f.from_s, t);
  const Stretch& s = plan.stretches[size_t(f.stretch)];
  return s.at(core::clamp(t, s.from_s, std::max(s.from_s, s.to_s - 1e-6))) - f.start;
}

Swing swing_at(double t, double lively, int seed) {
  if (lively <= 0) return {};
  const auto wave = [&](double seconds, double from) {
    return libm::sin(2 * core::kPi * t / seconds + from);
  };
  const double side = seed % 2 ? -1 : 1, own = seed * 1.7;
  // It begins off to one side and comes across.
  const double first = 2 * core::kPi * t / 2.3 + 1.1;
  return {lively * side * (0.44 * libm::sin(first) + 0.15 * wave(1.45, own)),
          lively * (0.17 * wave(1.9, own + 0.6) + 0.07 * wave(1.25, own + 2)),
          lively * side * 0.2 * libm::cos(first), 1 + lively * 0.13 * wave(2.7, own + 4)};
}

}  // namespace ge::movie
