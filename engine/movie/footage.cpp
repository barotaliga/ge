// A recording's players by time, and the slow motion clock (footage.hpp).
//
// ge:summary Players between frames, leaps kept, the recording's clock and its inverse
// ge:keywords movie footage find_ways facing
// ge:keywords recording player interpolate leap slow-motion clock inverse
// ge:skill movie
// ge:test tests/movie_footage_test.cpp
#include "movie/footage.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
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

void find_ways(FootagePlayer& player) {
  constexpr double kGoes = 60;    // units a second: slower, they keep the way they had
  constexpr double kRound = 0.1;  // the way is from so long before to so long after, s
  constexpr double kSoon = 0.04;  // a new one is turned to in about this, s
  constexpr double kFar = 300;    // over the ground, before someone who never turned is one untold
  std::vector<Taken>& f = player.frames;
  double way = f.empty() ? 0 : f[0].yaw, far = 0;
  bool going = false, turns = false;
  size_t from = 0, to = 0;
  for (size_t i = 0; i < f.size(); i++) {
    turns |= f[i].yaw != f[0].yaw || f[i].pitch != f[0].pitch;
    if (i > 0 && leapt(f[i - 1], f[i]))
      from = i, going = false;
    else if (i > 0)
      far += core::hypot(f[i].pos.x - f[i - 1].pos.x, f[i].pos.z - f[i - 1].pos.z);
    while (f[from].at_s < f[i].at_s - kRound) from++;
    to = std::max(to, i);
    while (to + 1 < f.size() && f[to + 1].at_s <= f[i].at_s + kRound && !leapt(f[to], f[to + 1]))
      to++;
    const double dx = f[to].pos.x - f[from].pos.x, dz = f[to].pos.z - f[from].pos.z;
    const double gap = f[to].at_s - f[from].at_s;
    if (gap > 0 && core::hypot(dx, dz) > kGoes * gap) {
      const double now = core::libm::atan2(dx, dz);
      const double since = going ? f[i].at_s - f[i - 1].at_s : kSoon;
      way += core::angle_diff(way, now) * std::min(1.0, since / kSoon);
      going = true;
    }
    f[i].way = way;
  }
  player.guessed = !turns && far > kFar;
  if (player.guessed)
    for (Taken& k : f) k.yaw = k.way;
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
  out.way = a.way + core::angle_diff(a.way, b.way) * t;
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
