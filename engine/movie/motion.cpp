// A movement read, written and asked (motion.hpp).
//
// ge:summary read_motion, write_motion, step_at: a smooth way between rows, the legs by the speed
// ge:keywords movie motion hermite interpolate legs gait backpedal row
// ge:skill movie
// ge:test tests/movie_motion_test.cpp
#include "movie/motion.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "input/text.hpp"
#include "movie/stage.hpp"

namespace ge::movie {
namespace {

constexpr double kStill = 15;       // slower than this over the ground they stand, units a second
constexpr double kShortest = 0.12;  // what the legs do for less than this is not shown, s
constexpr size_t kMostRows = 200000;

std::string digits(double v, int places) {
  std::array<char, 64> out{};
  std::snprintf(out.data(), out.size(), "%.*f", places, v);
  std::string s = out.data();
  if (s.find('.') != s.npos) {
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
  }
  return s == "-0" ? "0" : s;
}

Vec3 over(const Vec3& a, const Vec3& b, double s) {
  const double k = s > 0 ? 1 / s : 0;
  return {(b.x - a.x) * k, (b.y - a.y) * k, (b.z - a.z) * k};
}

}  // namespace

bool read_motion(std::string_view text, Motion& out, std::string& error) {
  out = {};
  bool header = false;
  const auto wrong = [&](int line, const std::string& what) {
    error = "line " + std::to_string(line) + ": " + what;
    return false;
  };
  for (const auto& [n, line] : input::text::lines(text)) {
    const std::vector<std::string> w = input::text::split_words(line);
    if (w.empty()) continue;
    if (!header) {
      if (w[0] == "ge-controls" || w[0] == "ge-moves") {
        error =
            "it is a recording of somebody's controls: make a movement of it first, with "
            "`controls film <it> <a name>.motion`";
        return false;
      }
      if (w.size() != 2 || w[0] != "ge-motion" || w[1] != "1")
        return wrong(n, "a movement begins with \"ge-motion 1\"");
      header = true;
      continue;
    }
    if (w[0] == "map" && w.size() == 2 && out.rows.empty()) {
      out.map = w[1];
      continue;
    }
    std::array<double, 6> v{};
    if (w.size() < v.size()) return wrong(n, "a line is: seconds x y z yaw up [air] [fires]");
    for (size_t i = 0; i < v.size(); i++) {
      const auto one = input::text::number(w[i]);
      if (!one || !std::isfinite(*one) || std::fabs(*one) > 1e7)
        return wrong(n, "\"" + w[i] + "\" stands where a number may: seconds x y z yaw up");
      v[i] = *one;
    }
    MotionRow r;
    r.at_s = v[0], r.pos = {v[1], v[2], v[3]}, r.yaw = v[4], r.up = v[5];
    for (size_t i = v.size(); i < w.size(); i++) {
      if (w[i] == "air")
        r.air = true;
      else if (w[i] == "fires")
        r.fires = true;
      else if (w[i] == "leaps")
        r.leaps = true;
      else
        return wrong(n, "\"" + w[i] + "\" stands where air, fires or leaps may");
    }
    if (!out.rows.empty() && r.at_s <= out.rows.back().at_s)
      return wrong(n, "the times only grow: this one is not after the line before it");
    if (out.rows.size() >= kMostRows) return wrong(n, "it is too long: cut it in two");
    out.rows.push_back(std::move(r));
  }
  if (out.rows.size() < 2) {
    error = "a movement has two lines or more with a time and a place";
    return false;
  }
  // Cut to a later stretch by hand, it begins there.
  const double first = out.rows.front().at_s;
  for (MotionRow& r : out.rows) r.at_s -= first;
  return true;
}

std::string write_motion(const Motion& motion, std::string_view about) {
  std::string out = "ge-motion 1\n";
  if (!about.empty()) (out += "# ") += std::string(about) + "\n";
  if (!motion.map.empty()) out += "map " + input::text::quote(motion.map) + "\n";
  out += "# seconds  x y z  yaw up\n";
  for (const MotionRow& r : motion.rows) {
    if (!r.note.empty()) out += "# " + r.note + "\n";
    std::string line = digits(r.at_s, 3);
    for (const double v : {r.pos.x, r.pos.y, r.pos.z}) line += " " + digits(v, 2);
    line += " " + digits(r.yaw, 2) + " " + digits(r.up, 2);
    if (r.air) line += " air";
    if (r.fires) line += " fires";
    if (r.leaps) line += " leaps";
    out += line + "\n";
  }
  return out;
}

void find_legs(std::vector<Step>& steps, const Figure* figure) {
  const double walk = figure && figure->walk.speed > 0 ? figure->walk.speed : 90;
  const double run = figure && figure->run.speed > 0 ? figure->run.speed : 220;
  const double runs = std::min((walk + run) / 2, walk * 1.6);
  // One with no jump of its own runs on through the air, as far as it goes anywhere up there.
  const bool jumps = figure && figure->clip(figure->air) >= 0;
  const auto flies = [&](const Step& s) { return s.air && jumps; };
  std::vector<double> gone(steps.size(), 0);  // over the ground to the next
  bool back = false;  // as it was until it clearly is not: a strafe is neither
  for (size_t i = 0; i < steps.size(); i++) {
    Step& s = steps[i];
    s.legs = flies(s) ? Step::Legs::air : Step::Legs::stand;
    if (i + 1 == steps.size() || steps[i + 1].leaps) continue;
    const Step& next = steps[i + 1];
    const double x = next.pos.x - s.pos.x, z = next.pos.z - s.pos.z, far = core::hypot(x, z);
    const double ahead = x * core::libm::sin(s.yaw) + z * core::libm::cos(s.yaw);
    if (far > 0.5) back = ahead < far * (back ? -0.3 : -0.75);
    const double took = next.at_s - s.at_s, speed = far / std::max(1e-6, took);
    // No floor pulls the feet along up there: at most the pace it runs at.
    const double trod = s.air ? std::min(far, run * took) : far;
    gone[i] = back ? -trod : trod;
    if (!flies(s) && speed > kStill) s.legs = speed > runs ? Step::Legs::run : Step::Legs::walk;
  }
  if (const size_t n = steps.size(); n > 1 && !flies(steps.back()) && !flies(steps[n - 2]))
    steps.back().legs = steps[n - 2].legs;
  // A beat too short to see is what comes before it, or after a landing or a stand what follows; a
  // jump shows however short.
  for (size_t i = 0; i < steps.size();) {
    size_t end = i + 1;
    while (end < steps.size() && steps[end].legs == steps[i].legs) end++;
    if (i > 0 && end < steps.size() && steps[i].legs != Step::Legs::air &&
        steps[end].at_s - steps[i].at_s < kShortest) {
      const Step::Legs before = steps[i - 1].legs;
      const bool on = before == Step::Legs::air || before == Step::Legs::stand;
      for (size_t k = i; k < end; k++) steps[k].legs = on ? steps[end].legs : before;
    }
    i = end;
  }
  // Rounds and not units: a walk that becomes a run goes on from the same foot.
  const auto stride = [&](Step::Legs legs) {
    const double one = !figure                   ? 0
                       : legs == Step::Legs::run ? figure->run.stride
                                                 : figure->walk.stride;
    return one > 0 ? one : 100;
  };
  for (size_t i = 0; i < steps.size(); i++) {
    Step& s = steps[i];
    s.rounds = i > 0 ? steps[i - 1].rounds + gone[i - 1] / stride(steps[i - 1].legs) : 0;
    s.since = i > 0 && s.legs == steps[i - 1].legs ? steps[i - 1].since : s.at_s;
  }
}

Step step_at(const std::vector<Step>& steps, double t) {
  const auto it = std::ranges::upper_bound(steps, t, {}, &Step::at_s);
  if (it == steps.begin()) return steps.front();
  if (it == steps.end()) return steps.back();
  const size_t i = size_t(it - steps.begin()) - 1;
  const Step &a = steps[i], &b = steps[i + 1];
  Step s = a;
  if (b.leaps) return s;
  const double lasts = b.at_s - a.at_s, w = (t - a.at_s) / lasts;
  // How fast they pass a step: as on both sides of it, or, where a jump begins or ends, a leap
  // comes or the way starts, as on this side alone.
  const Vec3 mine = over(a.pos, b.pos, lasts);
  const auto pass = [&](size_t at, size_t from, size_t to, bool joined) {
    if (!joined) return mine;
    const Step &p = steps[from], &q = steps[at], &r = steps[to];
    const double first = q.at_s - p.at_s, second = r.at_s - q.at_s;
    const Vec3 u = over(p.pos, q.pos, first), v = over(q.pos, r.pos, second);
    const double k = first / (first + second);
    return Vec3{core::lerp(u.x, v.x, k), core::lerp(u.y, v.y, k), core::lerp(u.z, v.z, k)};
  };
  const Vec3 in = pass(i, i > 0 ? i - 1 : 0, i + 1, i > 0 && steps[i - 1].air == a.air && !a.leaps);
  const Vec3 out = pass(i + 1, i, std::min(i + 2, steps.size() - 1),
                        i + 2 < steps.size() && b.air == a.air && !steps[i + 2].leaps);
  const double w2 = w * w, w3 = w2 * w;
  const double ka = 2 * w3 - 3 * w2 + 1, kb = 3 * w2 - 2 * w3;
  const double ki = (w3 - 2 * w2 + w) * lasts, ko = (w3 - w2) * lasts;
  const auto one = [&](double p, double q, double u, double v) {
    return p * ka + q * kb + u * ki + v * ko;
  };
  s.pos = {one(a.pos.x, b.pos.x, in.x, out.x), one(a.pos.y, b.pos.y, in.y, out.y),
           one(a.pos.z, b.pos.z, in.z, out.z)};
  s.yaw = a.yaw + core::angle_diff(a.yaw, b.yaw) * w;
  s.pitch = core::lerp(a.pitch, b.pitch, w);
  s.rounds = core::lerp(a.rounds, b.rounds, w);
  s.at_s = t;
  return s;
}

}  // namespace ge::movie
