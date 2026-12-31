// A recording's players by time, and the slow motion clock (footage.hpp).
//
// ge:summary Players between frames, leaps kept, the recording's clock and its inverse
// ge:keywords movie footage recording player interpolate leap slow-motion clock inverse
// ge:skill movie
// ge:test tests/movie_footage_test.cpp
#include "movie/footage.hpp"

#include <algorithm>
#include <cmath>

#include "core/math.hpp"
#include "input/text.hpp"

namespace ge::movie {
namespace {

constexpr double kLeap = 2500;  // units a second: past it, it was moved, it did not run there

bool same(std::string_view a, std::string_view b) {
  const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
  return std::ranges::equal(a, b, {}, low, low);
}

// The recording's seconds gone by `t` seconds into a pace.
double covered(const Stretch::Pace& p, double t) {
  const double change = p.to_s - p.from_s, in = std::min(t, change);
  double s = 0;
  if (change > 0) s = p.from * in + (p.to - p.from) * in * in / change / 2;
  return s + p.to * std::max(0.0, t - std::max(0.0, change));
}

}  // namespace

int Footage::player(std::string_view named) const {
  if (named.size() > 1 && named[0] == '#') {
    const auto n = input::text::number(named.substr(1));
    if (n && *n >= 1 && *n <= double(players.size())) return static_cast<int>(*n) - 1;
  }
  for (size_t i = 0; i < players.size(); i++)
    if (same(players[i].name, named)) return static_cast<int>(i);
  return -1;
}

bool leapt(const Taken& from, const Taken& to) {
  constexpr double kElsewhere = 64;
  const double far =
      core::hypot3(to.pos.x - from.pos.x, to.pos.y - from.pos.y, to.pos.z - from.pos.z);
  return far > kLeap * (to.at_s - from.at_s) || (!from.there && to.there && far > kElsewhere);
}

Taken taken_at(const FootagePlayer& player, double at_s) {
  const std::vector<Taken>& f = player.frames;
  if (f.empty()) return {at_s, {}, 0, 0, false};
  const auto next = std::ranges::upper_bound(f, at_s, {}, &Taken::at_s);
  if (next == f.begin()) return f.front();
  const Taken& a = *(next - 1);
  if (next == f.end()) return a;
  const Taken& b = *next;
  const double gap = b.at_s - a.at_s;
  if (gap <= 0 || leapt(a, b) || a.there != b.there) return a;
  const double t = (at_s - a.at_s) / gap;
  Taken out = a;
  out.at_s = at_s;
  out.pos = {core::lerp(a.pos.x, b.pos.x, t), core::lerp(a.pos.y, b.pos.y, t),
             core::lerp(a.pos.z, b.pos.z, t)};
  out.yaw = a.yaw + core::angle_diff(a.yaw, b.yaw) * t;
  out.pitch = core::lerp(a.pitch, b.pitch, t);
  return out;
}

double Stretch::at(double film_s) const {
  double done = start;
  for (size_t i = 0; i < paces.size(); i++) {
    const Pace& p = paces[i];
    if (film_s <= p.from_s && i > 0) break;
    const double end = i + 1 < paces.size() ? std::min(film_s, paces[i + 1].from_s) : film_s;
    done += covered(p, std::max(0.0, end - p.from_s));
  }
  return done;
}

double Stretch::speed(double film_s) const {
  double v = 1;
  for (const Pace& p : paces) {
    if (film_s < p.from_s) break;
    const double change = p.to_s - p.from_s;
    v = change > 0 ? core::lerp(p.from, p.to, std::min(1.0, (film_s - p.from_s) / change)) : p.to;
  }
  return v;
}

double Stretch::film(double when) const {
  double low = from_s, high = from_s + 1;
  for (int i = 0; i < 40 && at(high) < when; i++) high = from_s + (high - from_s) * 2;
  for (int i = 0; i < 60; i++) {
    const double mid = (low + high) / 2;
    (at(mid) < when ? low : high) = mid;
  }
  return high;
}

}  // namespace ge::movie
