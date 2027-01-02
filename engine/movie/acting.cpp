// The ways worked out (acting.hpp).
//
// ge:summary lay_way, throw_move and lay_motion: points on the ground, gravity, a movement turned
// ge:keywords movie acting corner stairs gravity arc lift wall clear steps
// ge:skill movie
// ge:test tests/movie_motion_test.cpp
#include "movie/acting.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::movie {
namespace {

constexpr double kStep = 8;     // between two points of a way, units
constexpr double kCorner = 28;  // how early a corner is cut, units

double plan_length(const Vec3& a, const Vec3& b) { return core::hypot(b.x - a.x, b.z - a.z); }
Vec3 mix(const Vec3& a, const Vec3& b, double t) {
  return {core::lerp(a.x, b.x, t), core::lerp(a.y, b.y, t), core::lerp(a.z, b.z, t)};
}

// The ground under every step a foot is on; in the air, from where they left it to where they
// come down. At home a step far off the ground under it (a lift, a bridge that moved) keeps the
// height it had.
void set_down(const Stage& stage, std::vector<Step>& steps, bool home) {
  if (!stage.stand) return;
  const size_t n = steps.size();
  std::vector<double> lift(n, 0);
  std::vector<size_t> on;
  for (size_t i = 0; i < n; i++)
    if (!steps[i].air) {
      lift[i] = stage.stand(steps[i].pos).y - steps[i].pos.y;
      on.push_back(i);
    }
  if (on.empty()) return;
  if (home) {
    std::vector<double> sorted;
    sorted.reserve(on.size());
    for (const size_t i : on) sorted.push_back(lift[i]);
    std::ranges::nth_element(sorted, sorted.begin() + static_cast<std::ptrdiff_t>(on.size() / 2));
    const double usual = sorted[on.size() / 2];
    constexpr double kOff = 12;
    for (const size_t i : on)
      if (std::fabs(lift[i] - usual) > kOff) lift[i] = usual;
  }
  for (size_t i = 0, next = 0; i < n; i++) {
    while (next < on.size() && on[next] < i) next++;
    if (next < on.size() && on[next] == i) continue;
    if (next == 0)
      lift[i] = lift[on.front()];
    else if (next == on.size())
      lift[i] = lift[on.back()];
    else {
      const size_t a = on[next - 1], b = on[next];
      const double w = (steps[i].at_s - steps[a].at_s) / (steps[b].at_s - steps[a].at_s);
      lift[i] = core::lerp(lift[a], lift[b], w);
    }
  }
  // A stair is stepped up over two steps, not one.
  for (size_t i = 0; i < n; i++) {
    const bool eased = i > 0 && i + 1 < n && !steps[i].air && !steps[i - 1].air &&
                       !steps[i + 1].air && !steps[i].leaps && !steps[i + 1].leaps;
    steps[i].pos.y += eased ? (lift[i - 1] + lift[i] + lift[i + 1]) / 3 : lift[i];
  }
}

}  // namespace

void lay_way(const Stage& stage, const std::vector<Vec3>& corners, bool feet,
             std::vector<Vec3>& way, std::vector<double>& at) {
  std::vector<Vec3> fine{corners.front()};
  const auto straight = [&](const Vec3& to) {
    const Vec3 from = fine.back();
    const int n = std::max(1, static_cast<int>(std::ceil(plan_length(from, to) / kStep)));
    for (int i = 1; i <= n; i++) fine.push_back(mix(from, to, double(i) / n));
  };
  for (size_t i = 1; i + 1 < corners.size(); i++) {
    const Vec3 &a = corners[i - 1], &b = corners[i], &c = corners[i + 1];
    const double ab = plan_length(a, b), bc = plan_length(b, c);
    const double cut = std::min({kCorner, ab / 2, bc / 2});
    if (cut < 1) {
      straight(b);
      continue;
    }
    const Vec3 in = mix(b, a, cut / ab), out = mix(b, c, cut / bc);
    straight(in);
    constexpr int kArc = 6;
    for (int k = 1; k <= kArc; k++) {
      const double t = double(k) / kArc;
      fine.push_back(mix(mix(in, b, t), mix(b, out, t), t));
    }
  }
  straight(corners.back());
  if (feet && stage.stand) {
    for (size_t i = 1; i + 1 < fine.size(); i++) fine[i] = stage.stand(fine[i]);
    std::vector<Vec3> eased = fine;
    for (size_t i = 1; i + 1 < fine.size(); i++)
      eased[i].y = (fine[i - 1].y + fine[i].y + fine[i + 1].y) / 3;
    fine = std::move(eased);
  }
  way = std::move(fine);
  at.assign(way.size(), 0);
  for (size_t i = 1; i < way.size(); i++) {
    const Vec3 &a = way[i - 1], &b = way[i];
    at[i] = at[i - 1] + (feet ? plan_length(a, b) : core::hypot3(b.x - a.x, b.y - a.y, b.z - a.z));
  }
}

void throw_move(const Stage& stage, Move& m, const Direction& d) {
  constexpr double kLow = 45;  // a hop on the spot, units
  const Vec3 &a = m.way.front(), &b = m.way.back();
  const double up = b.y - a.y, far = plan_length(a, b), fall = std::max(1.0, stage.gravity);
  m.seconds = d.seconds >= 0 ? d.seconds : d.speed > 0 ? core::hypot(far, up) / d.speed : -1;
  m.arc = fall * m.seconds * m.seconds / 2;
  if (d.high < 0 && m.seconds >= 0) return;
  // Its top over where it starts; thrown at 45 degrees unless it is said.
  const double high = d.high >= 0 ? d.high : std::max(kLow, far / 4);
  const double top = std::max(0.0, up) + high;
  m.arc = 2 * top - up + 2 * std::sqrt(top * (top - up));
  if (m.seconds < 0) m.seconds = std::sqrt(2 * m.arc / fall);
}

void lay_motion(const Stage& stage, const Motion& motion, const Begins& begins,
                const Figure* figure, double seconds, Move& m, std::vector<double>& fires,
                std::vector<std::string>& odd) {
  const MotionRow& first = motion.rows.front();
  const Vec3 from = to_engine(stage.axes, first.pos);
  const double turn = begins.turned ? begins.yaw - yaw_of(stage.axes, first.yaw) : 0;
  const double c = core::libm::cos(turn), s = core::libm::sin(turn);
  const double scale = seconds > 0 ? seconds / motion.seconds() : 1;
  m.on = Move::On::acted;
  m.seconds = motion.seconds() * scale;
  m.steps.clear();
  for (const MotionRow& r : motion.rows) {
    Step p;
    p.at_s = r.at_s * scale;
    p.pos = to_engine(stage.axes, r.pos);
    if (begins.moved || begins.turned) {
      const Vec3 by{p.pos.x - from.x, p.pos.y - from.y, p.pos.z - from.z};
      const Vec3& to = begins.moved ? begins.at : from;
      p.pos = {to.x + by.x * c + by.z * s, to.y + by.y, to.z - by.x * s + by.z * c};
    }
    p.yaw = yaw_of(stage.axes, r.yaw) + turn;
    p.pitch = r.up * core::kPi / 180;
    p.air = r.air, p.leaps = r.leaps;
    m.steps.push_back(p);
    if (r.fires) fires.push_back(p.at_s);
  }
  const bool home = !begins.moved && !begins.turned;
  set_down(stage, m.steps, home);
  find_legs(m.steps, figure);
  m.way.clear(), m.at.clear();
  for (const Step& p : m.steps) {
    const double far = m.way.empty() || p.leaps
                           ? 0
                           : core::hypot3(p.pos.x - m.way.back().x, p.pos.y - m.way.back().y,
                                          p.pos.z - m.way.back().z);
    m.at.push_back(m.at.empty() ? 0 : m.at.back() + far);
    m.way.push_back(p.pos);
  }
  m.length = m.at.back();
  if (home || !stage.clear) return;
  const double chest = figure ? figure->eyes * 0.6 : 0;
  for (size_t i = 1; i < m.steps.size(); i++) {
    Vec3 a = m.steps[i - 1].pos, b = m.steps[i].pos;
    a.y += chest, b.y += chest;
    if (m.steps[i].leaps || stage.clear(a, b, nullptr) >= 1) continue;
    const double at = std::round(m.steps[i - 1].at_s * 10) / 10;
    std::string when = std::to_string(at);
    when.resize(when.find('.') + 2);
    odd.push_back("goes through a wall " + when +
                  " seconds into it: begin it somewhere else or turn it with `facing`");
    return;
  }
}

}  // namespace ge::movie
