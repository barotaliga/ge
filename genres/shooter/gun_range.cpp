// The gun range's runs and its verdicts (gun_range.hpp says what is measured and how it is held).
//
// ge:summary The gun range: the hold counted, the marks read off the wall, blows, the faults named
// ge:keywords gun-range range_fire range_faults spread root-mean-square standard-error rounds gap
// ge:skill shooter
// ge:test tests/shooter_gun_range_test.cpp
#include "shooter/gun_range.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "core/num_text.hpp"

namespace ge::shooter {

namespace {

using core::num::to_fixed;

constexpr double kPatience = 5;      // s a gun may take to fire its first round
constexpr double kLongest = 90;      // s the trigger is held at most
constexpr int kBlows = 10;           // blows read off the body
constexpr double kChance = 3.5;      // standard errors let by
constexpr double kGrain = 0.15;      // thousandths a mark's own rounding may add
constexpr double kPlace = 0.6;       // units a centre may be off by the marks' rounding
constexpr double kFullWidth = 0.85;  // the share of the farthest reach some round must come to

// The rounds centred: the mean, the farthest and the root mean square off it, in units.
struct Laid {
  double mean = 0, wide = 0, rms = 0;
};

Laid laid(const std::vector<double>& v) {
  Laid l;
  if (v.empty()) return l;
  for (const double x : v) l.mean += x;
  l.mean /= static_cast<double>(v.size());
  for (const double x : v) {
    const double off = x - l.mean;
    l.wide = std::max(l.wide, std::fabs(off));
    l.rms += off * off;
  }
  l.rms = std::sqrt(l.rms / static_cast<double>(v.size()));
  return l;
}

// Where a round crosses the wall, units right and up from the aim's own point on it.
void mark(const RangeHost& host, const ViewAxes& ax, const RangeRound& r, RangeRead& out) {
  Vec3f at = r.at;
  const float ahead = dot(r.way, ax.forward);
  if (ahead > 0) at = mad(at, (host.wall - dot(at - host.eye, ax.forward)) / ahead, r.way);
  const Vec3f off = at - host.eye;
  out.right.push_back(static_cast<double>(dot(off, ax.right)));
  out.up.push_back(static_cast<double>(dot(off, ax.up)));
}

void read_blows(RangeHost& host, int gun, RangeRead& out) {
  if (!host.arm(gun, true)) return;
  RangeStep s;
  host.step(false, s);
  const double from = s.time;
  int blows = 0;
  while (blows < kBlows && s.time < from + kLongest / 3) {
    s = {};
    host.step(true, s);
    if (s.damage <= 0) continue;
    out.ours.damage_least = blows == 0 ? s.damage : std::min(out.ours.damage_least, s.damage);
    out.ours.damage_most = std::max(out.ours.damage_most, s.damage);
    blows++;
  }
}

}  // namespace

RangeRead range_fire(RangeHost& host, int gun, int marks) {
  RangeRead out;
  if (!host.arm(gun, false)) return out;
  const ViewAxes ax = angle_vectors(host.angles);
  RangeStep s;
  host.step(false, s);
  const double from = s.time;
  double first = -1, second = -1, last = -1;
  int rounds = 0;
  for (;;) {
    s = {};
    host.step(true, s);
    if (first < 0 && s.time > from + kPatience) return out;
    if (s.time > from + kLongest) break;
    if (first >= 0 && s.time >= first + kRangeHold &&
        (out.right.empty() || static_cast<int>(out.right.size()) >= marks))
      break;
    if (s.rounds.empty()) continue;
    if (first < 0)
      first = s.time;
    else if (second < 0)
      second = s.time;
    last = s.time;
    out.shots++;
    for (const RangeRound& r : s.rounds) {
      rounds += r.count;
      // A small bias keeps a shot due as the hold ends out of it, whichever way its time rounds.
      if (s.time < first + kRangeHold - 1e-3) out.ours.rounds += r.count;
      if (r.marked) mark(host, ax, r, out);
    }
  }
  if (first < 0) return out;
  out.ok = true;
  out.ours.per_shot = static_cast<float>(rounds) / static_cast<float>(out.shots);
  // The first gap is left out: a hand found ready may start a shot a step sooner than one that has
  // just fired.
  if (out.shots > 2) out.ours.gap = static_cast<float>((last - second) / (out.shots - 2));
  const Laid across = laid(out.right), up = laid(out.up);
  const double per = 1000.0 / static_cast<double>(host.wall);
  out.ours.right = static_cast<float>(across.mean);
  out.ours.up = static_cast<float>(up.mean);
  out.ours.wide_right = static_cast<float>(across.wide * per);
  out.ours.wide_up = static_cast<float>(up.wide * per);
  out.ours.rms_right = static_cast<float>(across.rms * per);
  out.ours.rms_up = static_cast<float>(up.rms * per);
  read_blows(host, gun, out);
  return out;
}

std::vector<std::string> range_faults(const RangeGun& gun, const RangeRead& read,
                                      const RangeHost& host) {
  std::vector<std::string> out;
  if (!read.ok) return {gun.name + " never fired"};
  const RangeNumbers& a = read.ours;
  const RangeNumbers& b = gun.original;
  const auto say = [&](const std::string& what, double ours, double theirs, int digits) {
    out.push_back(gun.name + ": " + what + " " + to_fixed(ours, digits) + ", the game's " +
                  to_fixed(theirs, digits));
  };
  const auto d = [](float v) { return static_cast<double>(v); };
  if (std::fabs(d(a.per_shot) - d(b.per_shot)) > 0.02 * d(b.per_shot))
    say("rounds a shot", d(a.per_shot), d(b.per_shot), 2);
  if (static_cast<double>(std::abs(a.rounds - b.rounds)) > std::ceil(d(b.per_shot)))
    say("rounds in the hold", a.rounds, b.rounds, 0);
  if (std::fabs(d(a.gap) - d(b.gap)) > host.step_time + 1e-4)
    say("seconds between shots", d(a.gap), d(b.gap), 3);
  const double n = std::max<double>(1, static_cast<double>(read.right.size()));
  // The farthest is measured from the rounds' own centre, which chance moves too.
  const auto side = [&](const std::string& way, float mean, float mean_of, float wide,
                        float wide_of, float rms, float rms_of) {
    const double wall = static_cast<double>(host.wall) / 1000.0;
    const double drift = kChance * d(rms_of) / std::sqrt(n);
    if (std::fabs(d(mean) - d(mean_of)) > kPlace + drift * wall)
      say("units " + way + " of the aim", d(mean), d(mean_of), 1);
    if (d(wide) > d(wide_of) + drift + kGrain || d(wide) < d(wide_of) * kFullWidth - drift - kGrain)
      say("farthest " + way + ", thousandths", d(wide), d(wide_of), 1);
    if (std::fabs(d(rms) - d(rms_of)) > kGrain + kChance * d(rms_of) / std::sqrt(2 * n))
      say("spread " + way + ", thousandths", d(rms), d(rms_of), 2);
  };
  side("right", a.right, b.right, a.wide_right, b.wide_right, a.rms_right, b.rms_right);
  side("up", a.up, b.up, a.wide_up, b.wide_up, a.rms_up, b.rms_up);
  if (b.damage_most > 0) {
    if (a.damage_least < b.damage_least - 0.01f)
      say("the least damage", d(a.damage_least), d(b.damage_least), 1);
    if (a.damage_most > b.damage_most + 0.01f || a.damage_most <= 0)
      say("the most damage", d(a.damage_most), d(b.damage_most), 1);
  }
  return out;
}

std::shared_ptr<const brush::Map> box_map(std::span<const RangeBox> boxes,
                                          std::span<const Vec3f> starts, std::string* error) {
  brush::BrushWorld w;
  w.models.resize(1);
  for (const RangeBox& b : boxes) {
    const float lo[3] = {b.lo.x, b.lo.y, b.lo.z}, hi[3] = {b.hi.x, b.hi.y, b.hi.z};
    w.models[0].push_back(brush::box_brush(lo, hi));
  }
  // Each start in the names every game of the family reads.
  for (const Vec3f& s : starts) {
    const auto whole = [](float v) { return std::to_string(static_cast<int>(v)); };
    const std::string origin = whole(s.x) + " " + whole(s.y) + " " + whole(s.z);
    for (const char* name : {"info_player_start", "info_player_deathmatch"}) {
      brush::Entity e;
      e.pairs = {{"classname", name}, {"origin", origin}, {"angle", "0"}};
      w.entities.push_back(e);
    }
  }
  std::vector<uint8_t> bytes;
  std::string why;
  auto map = std::make_shared<brush::Map>();
  if (!brush::write_brush_world(w, &bytes, &why) || !brush::read_bsp(bytes, map.get(), &why)) {
    if (error != nullptr) *error = why;
    return nullptr;
  }
  return map;
}

std::shared_ptr<const brush::Map> range_map(std::string* error) {
  constexpr Vec3f kStarts[] = {{0, 0, 24}, {-200, 0, 24}};
  return box_map(kRangeBoxes, kStarts, error);
}

}  // namespace ge::shooter
