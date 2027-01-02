// What a timeline answers once it is made (plan.hpp): who is dead, which page or recording is up,
// how far along a move or a way something is.
//
// ge:summary The plan asked: dead, page, stretch; travelled, moved and along a way; reading_time
// ge:keywords movie plan subtitle_lines
// ge:keywords travelled moved along ease arc way reading-time stretch page dead
// ge:skill movie
// ge:test tests/movie_plan_test.cpp
#include <algorithm>

#include "core/math.hpp"
#include "movie/plan.hpp"

namespace ge::movie {
namespace {

Vec3 mix(const Vec3& a, const Vec3& b, double t) {
  return {core::lerp(a.x, b.x, t), core::lerp(a.y, b.y, t), core::lerp(a.z, b.z, t)};
}

}  // namespace

const Death* ActorTrack::dead(double t) const {
  for (const Death& d : deaths)
    if (t >= d.from_s && t < d.to_s) return &d;
  return nullptr;
}

const Page* Plan::page(double t) const {
  for (const Page& p : pages)
    if (t >= p.from_s && t < p.to_s) return &p;
  return nullptr;
}

const Stretch* Plan::stretch(double t) const {
  for (const Stretch& s : stretches)
    if (t >= s.from_s && t < s.to_s) return &s;
  return nullptr;
}

double reading_time(std::string_view text) {
  return std::max(1.2, 0.5 + static_cast<double>(text.size()) / 16);
}

std::vector<std::string> subtitle_lines(std::string rest) {
  std::vector<std::string> parts;
  while (rest.size() > kSubtitleLetters) {
    // The last sentence's end that fits, else the last comma, else the last space.
    size_t cut = std::string::npos;
    for (const std::string_view ends : {".!?", ",;:", " "}) {
      for (size_t i = kSubtitleLetters; i > kSubtitleLetters / 3; i--) {
        const size_t before = i - 1;
        if (ends.find(rest[before]) != ends.npos && (rest[i] == ' ' || rest[before] == ' ')) {
          cut = i;
          break;
        }
      }
      if (cut != std::string::npos) break;
    }
    if (cut == std::string::npos) cut = kSubtitleLetters;
    parts.push_back(rest.substr(0, cut));
    rest.erase(0, cut);
    rest.erase(0, std::min(rest.find_first_not_of(' '), rest.size()));
  }
  if (!rest.empty()) parts.push_back(rest);
  return parts;
}

void find_leaps(const Plan& plan, ActorTrack& a) {
  if (a.flies) return;
  if (!a.player) {
    constexpr double kElsewhere = 24;
    for (size_t i = 1; i < a.moves.size(); i++) {
      const Move &m = a.moves[i], &before = a.moves[i - 1];
      const Vec3 from = moved(before, plan.since(before.from_s, m.from_s));
      const Vec3& to = m.way[0];
      if (core::hypot3(to.x - from.x, to.y - from.y, to.z - from.z) > kElsewhere)
        a.leaps.push_back({m.from_s, false});
      for (const Step& s : m.steps)
        if (s.leaps) a.leaps.push_back({plan.after(m.from_s, s.at_s), false});
    }
    return;
  }
  for (const Stretch& s : plan.stretches) {
    const int who = a.in[size_t(s.footage)];
    if (who < 0) continue;
    const std::vector<Taken>& f = plan.footage[size_t(s.footage)].players[size_t(who)].frames;
    const double end = s.at(s.to_s);
    for (size_t i = 1; i < f.size(); i++)
      if (f[i].at_s > s.start && f[i].at_s < end && leapt(f[i - 1], f[i]))
        a.leaps.push_back({s.film(f[i].at_s), !f[i - 1].there});
  }
}

double travelled(double length, double seconds, double t, Ease ease) {
  if (t >= seconds) return length;
  if (t <= 0) return 0;
  if (ease == Ease::even) return length * t / seconds;
  const double ramp = std::min(kMoveStart, seconds / 2);
  const bool slow = ease == Ease::gentle;
  const double top = length / (seconds - (slow ? ramp : ramp / 2));
  if (slow && t < ramp) return top * t * t / ramp / 2;
  if (t > seconds - ramp) {
    const double left = seconds - t;
    return length - top * left * left / ramp / 2;
  }
  return top * (slow ? t - ramp / 2 : t);
}

Vec3 moved(const Move& m, double t) {
  if (m.on == Move::On::acted) return step_at(m.steps, t).pos;
  if (m.on != Move::On::air)
    return along(m.way, m.at, travelled(m.at.back(), m.seconds, t, m.ease));
  const double w = m.seconds > 0 ? core::clamp(t / m.seconds, 0, 1) : 1;
  Vec3 at = mix(m.way.front(), m.way.back(), w);
  at.y += m.arc * w * (1 - w);
  return at;
}

Vec3 speed_of(const Move& m, double t) {
  constexpr double kD = 1.0 / 120;
  // Of this move alone: the next may begin somewhere else. Nor over a leap in it.
  double t0 = std::max(0.0, t - kD), t1 = std::min(m.seconds, t + kD);
  for (const Step& s : m.steps)
    if (s.leaps && s.at_s > t0 && s.at_s <= t1) (s.at_s <= t ? t0 : t1) = s.at_s <= t ? s.at_s : t;
  if (t1 <= t0) return {0, 0, 0};
  const Vec3 a = moved(m, t0), b = moved(m, t1);
  const double k = 1 / (t1 - t0);
  return {(b.x - a.x) * k, (b.y - a.y) * k, (b.z - a.z) * k};
}

Vec3 along(const std::vector<Vec3>& way, const std::vector<double>& at, double s) {
  if (way.size() < 2 || s <= 0) return way.front();
  if (s >= at.back()) return way.back();
  const size_t i = size_t(std::ranges::upper_bound(at, s) - at.begin());
  const double gap = at[i] - at[i - 1];
  return mix(way[i - 1], way[i], gap > 0 ? (s - at[i - 1]) / gap : 1);
}

double heading_along(const Move& m, double t) {
  if (m.on == Move::On::acted) {
    const Vec3 v = speed_of(m, t);
    constexpr double kGoes = 20;  // slower than this it goes nowhere: the way it looks
    return core::hypot(v.x, v.z) > kGoes ? core::libm::atan2(v.x, v.z) : step_at(m.steps, t).yaw;
  }
  constexpr double kAhead = 18;
  const double s = travelled(m.at.back(), m.seconds, t, m.ease);
  const double a = core::clamp(s - kAhead / 3, 0, std::max(0.0, m.at.back() - kAhead));
  const Vec3 from = along(m.way, m.at, a), to = along(m.way, m.at, a + kAhead);
  return core::libm::atan2(to.x - from.x, to.z - from.z);
}

}  // namespace ge::movie
