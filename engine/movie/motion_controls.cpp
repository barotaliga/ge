// A recording's places, mouse and buttons put together as a movement (motion_controls.hpp).
//
// ge:summary motion_of: places joined by speeds and gravity, the mouse's turns, the fire button
// ge:keywords movie motion controls knots parabola take-off landing hop mouse-degrees attack bind
// ge:skill movie input
// ge:test tests/movie_motion_test.cpp
#include "movie/motion_controls.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <vector>

#include "core/math.hpp"
#include "input/event.hpp"
#include "input/text.hpp"

namespace ge::movie {
namespace {

constexpr double kEvery = 0.05;      // a row this often, s
constexpr double kApart = 0.012;     // two rows are no closer
constexpr double kFlat = 60;         // up or down slower than this is no fall, units a second
constexpr double kLaunch = 100;      // what leaves the ground goes up at this at least
constexpr double kClimbs = 200;      // and so fast to have come up without a stair
constexpr double kPlain = 64;        // a place this far off what the speeds reach was not run to
constexpr double kTouch = 0.03;      // on the ground between two hops, s
constexpr double kMostCounted = 50;  // mouse counts that say how far one turns the view

double wrapped(double degrees) { return degrees - 360 * std::floor((degrees + 180) / 360); }

// Where he was, and the mouse's whole way by then.
struct Knot {
  double at_s = 0;
  input::ControlsPlace place;
  std::array<double, 2> counts{};
};

// A moment in which the mouse moved: its whole way after it.
struct Turned {
  double at_s = 0;
  std::array<double, 2> counts{};
};

// The way between two knots.
struct Piece {
  enum class Kind : uint8_t { ground, fall, leap } kind = Kind::ground;
  double from = 0, to = 0;  // off the ground between these, by the recording's seconds
  double touch = -1;        // a hop: down and up again here
  double floor = 0;         // and how high that is
};

struct Maker {
  const input::ControlsFile& file;
  const MotionWishes& wishes;
  double gravity = 800;
  std::vector<Knot> knots{};
  std::vector<Turned> turns{};
  std::vector<Piece> pieces{};      // one fewer than the knots
  std::array<double, 2> degrees{};  // a count turns the yaw and the pitch by
  std::vector<double> shots{};
  std::vector<std::pair<double, std::string>> said{};

  static double seconds(uint64_t ns) { return static_cast<double>(ns) * 1e-9; }

  void read() {
    Knot k;
    if (file.start.place) {
      k.place = *file.start.place;
      knots.push_back(k);
    }
    std::array<double, 2> counts{};
    double before = 0;  // what a picture's place shows is what the one before it made
    for (const input::ControlsFrame& f : file.frames) {
      if (f.place && (knots.empty() || before > knots.back().at_s + kApart))
        knots.push_back({before, *f.place, counts});
      bool moved = false;
      for (const input::Event& e : f.q.events)
        if (e.type == input::EventType::mouse_motion)
          counts[0] += static_cast<double>(e.v[0]), counts[1] += static_cast<double>(e.v[1]),
              moved = true;
      before = seconds(f.t_ns);
      if (moved) turns.push_back({before, counts});
    }
    // A file with no speeds in it: how far it is from the place before to the one after.
    if (std::ranges::any_of(knots, [](const Knot& x) {
          return std::ranges::any_of(x.place.velocity, [](double v) { return v != 0; });
        }))
      return;
    for (size_t i = 0; i < knots.size(); i++) {
      const Knot &a = knots[i > 0 ? i - 1 : 0], &b = knots[std::min(i + 1, knots.size() - 1)];
      for (size_t n = 0; n < 3 && b.at_s > a.at_s; n++)
        knots[i].place.velocity[n] = (b.place.at[n] - a.place.at[n]) / (b.at_s - a.at_s);
    }
  }

  // The middle of what every stretch between two places says, so a pad's turn, a teleporter's and
  // a flick of more than half a turn in one of them change nothing.
  void find_degrees() {
    for (size_t axis = 0; axis < 2; axis++) {
      std::vector<double> each;
      for (size_t i = 1; i < knots.size(); i++) {
        const double n = knots[i].counts[axis] - knots[i - 1].counts[axis];
        const size_t angle = axis == 0 ? 1 : 0;
        if (std::fabs(n) >= kMostCounted)
          each.push_back(wrapped(knots[i].place.angles[angle] - knots[i - 1].place.angles[angle]) /
                         n);
      }
      if (each.empty()) continue;
      const auto mid = each.begin() + static_cast<std::ptrdiff_t>(each.size() / 2);
      std::ranges::nth_element(each, mid);
      degrees[axis] = *mid;
    }
  }

  std::array<double, 2> counted(double t) const {
    const auto it = std::ranges::upper_bound(turns, t + 1e-9, {}, &Turned::at_s);
    return it == turns.begin() ? std::array<double, 2>{} : (it - 1)->counts;
  }
  // Yaw (`axis` 0) or pitch at `t`, between the knots `i` and the next.
  double view(size_t i, size_t axis, double t) const {
    const Knot &a = knots[i], &b = knots[i + 1];
    const size_t angle = axis == 0 ? 1 : 0;
    const double from = a.place.angles[angle];
    const double whole = degrees[axis] * (b.counts[axis] - a.counts[axis]);
    const double rest = wrapped(b.place.angles[angle] - from - whole);
    const double w = core::clamp((t - a.at_s) / (b.at_s - a.at_s), 0, 1);
    const double part = pieces[i].kind == Piece::Kind::leap ? (t >= pieces[i].to ? 1 : 0) : w;
    return from + degrees[axis] * (counted(t)[axis] - a.counts[axis]) + rest * part;
  }

  // When he left the ground between two places, were he in the air at the second: what rose there
  // at the speed it then has, traced back to the floor.
  std::optional<double> left(const Knot& a, const Knot& b) const {
    const double v = b.place.velocity[2], up = b.place.at[2] - a.place.at[2];
    const double under = v * v + 2 * gravity * up;
    if (std::fabs(a.place.velocity[2]) > kFlat || under < -kFlat * kFlat) return std::nullopt;
    const double s = (-v + std::sqrt(std::max(0.0, under))) / gravity;  // in the air by then
    const double launch = v + gravity * s;
    if (s <= 0 || s > b.at_s - a.at_s + kApart) return std::nullopt;
    if (launch < kLaunch && (launch > kFlat || v > -kFlat)) return std::nullopt;
    if (std::fabs(v) <= kFlat && launch < kClimbs) return std::nullopt;
    return std::max(a.at_s, b.at_s - s);
  }
  // When he came down, were he in the air at the first.
  std::optional<double> landed(const Knot& a, const Knot& b) const {
    const double v = a.place.velocity[2], up = b.place.at[2] - a.place.at[2];
    const double under = v * v - 2 * gravity * up;
    if (std::fabs(b.place.velocity[2]) > kFlat || under < 0) return std::nullopt;
    const double s = (v + std::sqrt(under)) / gravity;
    if (s < 0 || s > b.at_s - a.at_s + kApart) return std::nullopt;
    return std::min(b.at_s, a.at_s + s);
  }
  // Down and up again between two places in the air: where the fall from the one meets the rise to
  // the other.
  bool hopped(const Knot& a, const Knot& b, Piece& p) const {
    const double lasts = b.at_s - a.at_s, va = a.place.velocity[2], vb = b.place.velocity[2];
    double best = 8;
    constexpr int kTried = 64;
    for (int i = 0; i <= kTried; i++) {
      const double t = lasts * i / kTried, s = lasts - t;
      if (va - gravity * t > 0 || vb + gravity * s < kLaunch) continue;
      const double down = a.place.at[2] + va * t - gravity * t * t / 2;
      const double rise = b.place.at[2] - vb * s - gravity * s * s / 2;
      if (std::fabs(down - rise) >= best) continue;
      best = std::fabs(down - rise);
      p.touch = a.at_s + t;
      p.floor = (down + rise) / 2;
    }
    return p.touch >= 0;
  }

  void find_pieces() {
    bool air = false;  // as the last one ended
    for (size_t i = 0; i + 1 < knots.size(); i++) {
      const Knot &a = knots[i], &b = knots[i + 1];
      const double lasts = b.at_s - a.at_s;
      Piece p;
      double off = 0;
      for (size_t k = 0; k < 2; k++) {
        const double by = (a.place.velocity[k] + b.place.velocity[k]) / 2 * lasts;
        const double d = b.place.at[k] - a.place.at[k] - by;
        off += d * d;
      }
      const double fastest =
          std::max({core::hypot(a.place.velocity[0], a.place.velocity[1]),
                    core::hypot(b.place.velocity[0], b.place.velocity[1]), 400.0});
      const double fell = b.place.velocity[2] - a.place.velocity[2] + gravity * lasts;
      const bool begins = air || i == 0;
      if (std::sqrt(off) > kPlain + fastest * lasts) {
        p = {Piece::Kind::leap, a.at_s, b.at_s};
        air = std::fabs(b.place.velocity[2]) > kFlat;
      } else if (std::fabs(fell) < gravity * lasts * 0.15 + 10 &&
                 std::fabs(b.place.at[2] - a.place.at[2] -
                           (a.place.velocity[2] + b.place.velocity[2]) / 2 * lasts) < 6) {
        p = {Piece::Kind::fall, a.at_s, b.at_s};
        air = true;
      } else if (const auto up = left(a, b)) {
        p = {Piece::Kind::fall, *up, b.at_s};
        air = true;
      } else if (const auto down = begins ? landed(a, b) : std::nullopt;
                 down && (air || std::fabs(a.place.velocity[2]) > kFlat)) {
        p = {Piece::Kind::fall, a.at_s, *down};
        air = false;
      } else if ((air || std::fabs(a.place.velocity[2]) > kFlat) && hopped(a, b, p)) {
        p.kind = Piece::Kind::fall, p.from = a.at_s, p.to = b.at_s;
        air = true;
      } else {
        air = false;
      }
      pieces.push_back(p);
    }
  }

  // Where he is at `t` in the piece `i`.
  Vec3 place(size_t i, double t) const {
    const Knot &a = knots[i], &b = knots[i + 1];
    const Piece& p = pieces[i];
    const double lasts = b.at_s - a.at_s, w = core::clamp((t - a.at_s) / lasts, 0, 1);
    std::array<double, 3> at{};
    if (p.kind == Piece::Kind::leap) {
      const Knot& k = t < p.to ? a : b;
      return {k.place.at[0], k.place.at[1], k.place.at[2]};
    }
    const double w2 = w * w, w3 = w2 * w;
    for (size_t k = 0; k < 3; k++)
      at[k] = a.place.at[k] * (2 * w3 - 3 * w2 + 1) + b.place.at[k] * (3 * w2 - 2 * w3) +
              a.place.velocity[k] * (w3 - 2 * w2 + w) * lasts +
              b.place.velocity[k] * (w3 - w2) * lasts;
    if (p.kind != Piece::Kind::fall) {
      // Stairs and slopes: even, or a step's sudden rise would swing above and below it.
      at[2] = core::lerp(a.place.at[2], b.place.at[2], w);
      return {at[0], at[1], at[2]};
    }
    // A throw from one height to another in just this time.
    const auto thrown = [&](double from, double to, double low, double high) {
      const double all = to - from, s = core::clamp(t - from, 0, all);
      if (all <= 0) return high;
      return low + ((high - low) / all + gravity * all / 2) * s - gravity * s * s / 2;
    };
    const double low = a.place.at[2], high = b.place.at[2];
    at[2] = p.touch < 0   ? thrown(p.from, p.to, low, high)
            : t < p.touch ? thrown(p.from, p.touch, low, p.floor)
                          : thrown(std::min(p.touch + kTouch, p.to), p.to, p.floor, high);
    return {at[0], at[1], at[2]};
  }
  bool in_air(size_t i, double t) const {
    const Piece& p = pieces[i];
    return p.kind == Piece::Kind::fall && t >= p.from - 1e-9 && t < p.to - 1e-9 &&
           (p.touch < 0 || t < p.touch - 1e-9 || t >= p.touch + kTouch - 1e-9);
  }

  // What a key or a button does in the game, its aliases opened.
  std::string does(const std::string& key) const {
    std::string command;
    for (const input::ControlsBind& b : file.start.binds)
      if (b.key == key && b.mode == "game") command = b.command;
    for (int deep = 0; deep < 4; deep++) {
      bool found = false;
      for (const auto& [name, body] : file.start.aliases)
        if (!name.empty() && command == name && body != command) {
          command = body;
          found = true;
          break;
        }
      if (!found) break;
    }
    return command;
  }
  // `words` has `+attack` as a command of its own.
  static bool has(std::string_view words, std::string_view command) {
    constexpr std::string_view kEnds = " ;\"\t";
    for (size_t at = words.find(command); at != words.npos; at = words.find(command, at + 1)) {
      const size_t end = at + command.size();
      if ((at == 0 || kEnds.find(words[at - 1]) != kEnds.npos) &&
          (end == words.size() || kEnds.find(words[end]) != kEnds.npos))
        return true;
    }
    return false;
  }

  void find_shots(double end) {
    constexpr std::array<std::string_view, input::kMouseButtons> kButtons{
        "mouse1", "mouse3", "mouse2", "mouse4", "mouse5"};
    std::map<std::string, double> down;  // the keys that fire, and since when
    const auto held = [&](double from, double to) {
      for (int i = 0;; i++) {
        const double t = from + i * std::max(0.05, wishes.again);
        if (i > 0 && t >= to - 1e-9) break;
        shots.push_back(t);
      }
    };
    for (const input::ControlsFrame& f : file.frames)
      for (const input::Event& e : f.q.events) {
        std::string key;
        if (e.type == input::EventType::mouse_button && e.code < kButtons.size())
          key = kButtons[e.code];
        else if (e.type == input::EventType::key && e.aux == 0 && wishes.key_name)
          key = wishes.key_name(e.code);
        if (key.empty()) continue;
        const double t = seconds(e.t_ns);
        const std::string command = does(key);
        if (e.v[0] == 0) {
          if (const auto it = down.find(key); it != down.end()) {
            held(it->second, t);
            down.erase(it);
          }
        } else if (has(command, "+attack")) {
          down.emplace(key, t);
        } else if (command.starts_with("impulse ") || command.starts_with("use ") ||
                   command.starts_with("weapon")) {
          if (said.empty() || said.back().second != command) said.emplace_back(t, command);
        }
      }
    for (const auto& [key, from] : down) held(from, end);
    std::ranges::sort(shots);
  }

  void write(Motion& out) {
    const double from = std::max(wishes.from, knots.front().at_s);
    const double to = std::min(wishes.to, knots.back().at_s);
    std::vector<double> times;
    for (int i = 0; from + i * kEvery < to - kApart; i++) times.push_back(from + i * kEvery);
    times.push_back(to);
    std::vector<double> exact;  // and these, which the others make way for
    for (const Piece& p : pieces)
      if (p.kind == Piece::Kind::leap)
        exact.push_back(p.to);
      else if (p.kind == Piece::Kind::fall) {
        exact.push_back(p.from), exact.push_back(p.to);
        if (p.touch >= 0) exact.push_back(p.touch), exact.push_back(p.touch + kTouch);
      }
    for (const double t : shots) exact.push_back(t);
    std::erase_if(exact, [&](double t) { return t <= from + kApart || t >= to - kApart; });
    std::erase_if(times, [&](double t) {
      return t != from && t != to &&
             std::ranges::any_of(exact, [&](double e) { return std::fabs(e - t) < kApart; });
    });
    for (const double t : exact)
      if (std::ranges::none_of(times, [&](double k) { return std::fabs(k - t) < 1e-3; }))
        times.push_back(t);
    std::ranges::sort(times);

    size_t i = 0;
    for (const double t : times) {
      while (i + 2 < knots.size() && knots[i + 1].at_s <= t + 1e-9) i++;
      MotionRow r;
      r.at_s = t - from;
      r.pos = place(i, t);
      const double yaw = wrapped(view(i, 0, t));
      r.yaw = yaw < 0 ? yaw + 360 : yaw;
      r.up = core::clamp(-wrapped(view(i, 1, t)), -89, 89);
      r.air = in_air(i, t);
      out.rows.push_back(r);
    }
    // Put down at once, and what was fired, on the rows made for them.
    const auto at = [&](double t) -> MotionRow* {
      if (t < from - kApart || t > to + kApart) return nullptr;
      return &*std::ranges::min_element(
          out.rows, {}, [&](const MotionRow& r) { return std::fabs(r.at_s + from - t); });
    };
    for (const Piece& p : pieces)
      if (MotionRow* r = p.kind == Piece::Kind::leap ? at(p.to) : nullptr)
        r->leaps = r != &out.rows.front();
    for (const double t : shots)
      if (MotionRow* r = at(t)) r->fires = true;
    for (const auto& [t, command] : said)
      if (MotionRow* r = at(t)) r->note += (r->note.empty() ? "" : "; ") + command;
    // Standing still is said once, and where it ends.
    std::vector<MotionRow> kept;
    const auto same = [](const MotionRow& a, const MotionRow& b) {
      return std::fabs(a.pos.x - b.pos.x) + std::fabs(a.pos.y - b.pos.y) +
                     std::fabs(a.pos.z - b.pos.z) <
                 0.02 &&
             std::fabs(a.yaw - b.yaw) + std::fabs(a.up - b.up) < 0.02 && a.air == b.air &&
             !b.fires && !b.leaps && b.note.empty();
    };
    for (size_t k = 0; k < out.rows.size(); k++)
      if (k == 0 || k + 1 == out.rows.size() || !same(kept.back(), out.rows[k]) ||
          !same(kept.back(), out.rows[k + 1]))
        kept.push_back(out.rows[k]);
    out.rows = std::move(kept);
  }
};

}  // namespace

bool motion_of(const input::ControlsFile& file, const MotionWishes& wishes, Motion& out,
               std::string& error) {
  out = {};
  Maker m{file, wishes};
  m.gravity = wishes.gravity;
  if (m.gravity <= 0) {
    m.gravity = 800;
    for (const auto& [name, value] : file.start.settings)
      if (name == "sv_gravity" || name == "g_gravity")
        if (const auto v = input::text::number(value); v && *v > 0) m.gravity = *v;
  }
  m.read();
  if (m.knots.size() < 2) {
    error =
        "it does not say where the player was: it is shorter than half a second, or was made "
        "with no map up";
    return false;
  }
  if (wishes.from >= m.knots.back().at_s || wishes.to <= wishes.from + kEvery) {
    error = "there is nothing of it between those two times: it is " +
            std::to_string(static_cast<int>(m.knots.back().at_s)) + " seconds long";
    return false;
  }
  m.find_degrees();
  m.find_pieces();
  m.find_shots(m.knots.back().at_s);
  out.map = file.start.fact("map");
  m.write(out);
  return true;
}

std::string starter_film(const Motion& motion, std::string_view title, std::string_view game,
                         std::string_view motion_file) {
  const MotionRow& r = motion.rows.front();
  const auto n = [](double v) { return input::text::num(std::round(v * 10) / 10); };
  std::string out = "movie " + input::text::quote(title) + "\n";
  if (!game.empty()) out += "game " + input::text::quote(game) + "\n";
  if (!motion.map.empty()) out += "map " + input::text::quote(motion.map) + "\n";
  out += "mark start " + n(r.pos.x) + " " + n(r.pos.y) + " " + n(r.pos.z) + " facing " + n(r.yaw) +
         "\nactor runner figure player at start\n"
         "camera chase behind runner 110 up 30\n\n"
         "scene \"As it was played\"\n  cut to chase\n  runner acts " +
         input::text::quote(motion_file) + "\n  wait 0.5\n";
  return out;
}

}  // namespace ge::movie
