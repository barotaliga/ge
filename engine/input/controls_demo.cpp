// A demo's moments sorted by player: one stretch recorded, or every stretch found
// (controls_demo.hpp).
//
// ge:summary Cuts one player's stretch into a recording and finds stretches from place to place
// ge:keywords controls-demo cut_controls find_controls stretch named-places player-by-name
// ge:skill input
// ge:test tests/input_controls_demo_test.cpp
#include "input/controls_demo.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>

namespace ge::input {
namespace {

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

using Players = std::map<int, std::string>;

std::string listed(const Players& players) {
  std::string out;
  for (const auto& [number, name] : players)
    out += (out.empty() ? "" : ", ") + std::to_string(number) + " " + name;
  return out.empty() ? "nobody" : out;
}

// Whether `w` is the player asked for. A whole name goes before a part of one.
struct Wanted {
  std::string word;
  Players all;
  std::optional<int> who;

  explicit Wanted(std::string_view player) : word(lower(player)) {}
  void see(const Watched& w) {
    std::string& name = all[w.player];
    if (name == w.name) return;
    name = w.name;
    who.reset();
    int parts = 0;
    for (const auto& [number, n] : all)
      if (word == std::to_string(number) || lower(n) == word) {
        who = number;
        return;
      }
    for (const auto& [number, n] : all)
      if (!word.empty() && lower(n).find(word) != std::string::npos) {
        who = number;
        parts++;
      }
    if (parts > 1) who.reset();
  }
};

using Point = std::array<double, 3>;
double apart(const Point& a, const Point& b) {
  return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

// The points a word means on this map: a place's three numbers, or every thing so called.
std::vector<Point> points(const std::string& word, const ControlsDemo& demo) {
  Point p{};
  char rest = 0;
  if (std::sscanf(word.c_str(), "%lf,%lf,%lf%c", p.data(), &p[1], &p[2], &rest) == 3) return {p};
  std::vector<Point> whole, part;
  const std::string w = lower(word);
  for (const auto& [name, at] : demo.places) {
    const std::string n = lower(name);
    if (n == w) whole.push_back(at);
    if (!w.empty() && n.find(w) != std::string::npos) part.push_back(at);
  }
  return whole.empty() ? part : whole;
}

std::string names(const ControlsDemo& demo) {
  std::vector<std::string> all;
  all.reserve(demo.places.size());
  for (const auto& [name, at] : demo.places) all.push_back(name);
  std::ranges::sort(all);
  const auto twice = std::ranges::unique(all);
  all.erase(twice.begin(), twice.end());
  std::string out;
  for (const std::string& n : all) out += (out.empty() ? "" : ", ") + n;
  return out;
}

bool near_one(const std::vector<Point>& all, const Point& at, double near) {
  return std::ranges::any_of(all, [&](const Point& p) { return apart(p, at) <= near; });
}

}  // namespace

bool cut_controls(const ControlsDemoReader& reader, const std::string& path, const ControlsCut& cut,
                  ControlsCutResult& out, std::string& error) {
  out = {};
  error.clear();
  ControlsDemo demo;
  Wanted he(cut.player);
  ControlsWatch watch;
  bool begun = false;
  double last = 0;
  const auto moment = [&](const Watched& w) {
    he.see(w);
    last = w.t;
    if (w.t > cut.to + 1e-9) return false;
    if (he.who != w.player || w.t < cut.from - 1e-9) return true;
    if (begun) return watch.add(w);
    if (w.dead) return true;
    if (!w.refused.empty()) {
      error = w.refused;
      return false;
    }
    if (!w.has_commands && !demo.moves) {
      error = "it does not hold the players' controls, and this game cannot work them out";
      return false;
    }
    Watched first = w;
    first.commands.clear();  // they came before it
    first.lost = 0;
    watch.begin(demo.start, demo.hands, demo.moves, first);
    begun = true;
    return true;
  };
  const bool read = reader.read(path, demo, moment, error);
  out.players.assign(he.all.begin(), he.all.end());
  if (!read || !error.empty()) {
    if (error.empty()) error = "it cannot be read";
    return false;
  }
  if (!begun || !(watch.seconds() > 0)) {
    char at[160];
    if (!he.who)
      error = "no one player is meant by \"" + cut.player + "\"; there are " + listed(he.all);
    else if (last < cut.from) {
      std::snprintf(at, sizeof at, "it ends at %.1f seconds", last);
      error = at;
    } else {
      std::snprintf(at, sizeof at, " did not play between %.2f and %.2f seconds", cut.from, cut.to);
      error = he.all[*he.who] + at;
    }
    return false;
  }
  out.exact = watch.exact();
  out.seconds = watch.seconds();
  out.ended = watch.ended();
  out.name = watch.name();
  out.file = watch.finish();
  return true;
}

bool find_controls(const ControlsDemoReader& reader, const std::string& path,
                   const ControlsSearch& search, std::vector<ControlsStretch>& out,
                   std::string& error) {
  out.clear();
  error.clear();
  ControlsDemo demo;
  Wanted he(search.player);
  struct Seen {
    double t = 0;
    std::optional<ControlsStretch> left;  // when he was last at the start
  };
  std::map<int, Seen> seen;
  std::vector<Point> start, end;
  std::string map = "\n";  // none yet
  const auto moment = [&](const Watched& w) {
    if (const std::string_view now = demo.start.fact("map"); now != map) {
      map = now;
      start = points(search.start, demo);
      end = points(search.end, demo);
      seen.clear();
      for (const auto& [word, at] :
           {std::pair{&search.start, &start}, std::pair{&search.end, &end}})
        if (at->empty())
          error = "\"" + *word + "\" is no place on " + map + ": give x,y,z" +
                  (demo.places.empty() ? "" : ", or one of " + names(demo));
      if (!error.empty()) return false;
    }
    he.see(w);
    if (!search.player.empty() && he.who != w.player) return true;
    Seen& s = seen[w.player];
    // Dead, wound or away in between: another way.
    if (w.dead || w.t < s.t || w.t > s.t + 1) s.left.reset();
    s.t = w.t;
    if (w.dead) return true;
    if (s.left && w.t - s.left->from > search.within) s.left.reset();
    if (near_one(start, w.place.at, search.near)) {
      s.left = {w.player, w.name, w.t, 0, std::hypot(w.place.velocity[0], w.place.velocity[1])};
    } else if (s.left && near_one(end, w.place.at, search.near)) {
      s.left->to = w.t;
      out.push_back(*s.left);
      s.left.reset();
    }
    return true;
  };
  if (!reader.read(path, demo, moment, error) || !error.empty()) {
    if (error.empty()) error = "it cannot be read";
    return false;
  }
  if (!search.player.empty() && !he.who) {
    error = "no one player is meant by \"" + search.player + "\"; there are " + listed(he.all);
    return false;
  }
  std::ranges::stable_sort(out, {}, [](const ControlsStretch& s) { return s.to - s.from; });
  return true;
}

}  // namespace ge::input
