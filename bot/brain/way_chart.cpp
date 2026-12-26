// ge:summary A campaign map's chart read, matched to the plan's steps, and its next stop chosen
// ge:keywords way_chart_read way_chart_apply way_chart_step chart waypoint-file campaign
// ge:skill shooterbots bots
// ge:test tests/bot_way_chart_test.cpp
#include "bot/brain/way_chart.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "bot/brain/way_book.hpp"
#include "bot/brain/way_parts.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

constexpr float kStopNear = 96;   // a stop's point is this near the thing it names, units
constexpr float kPlaceBy = 48;    // a place's node is this near its point at the most, units
constexpr float kPlaceWide = 16;  // a place is passed within this of its point (and his own box)

struct KindWord {
  const char* word;
  WayKind kind;
  bool place;
};
constexpr KindWord kWords[] = {{"button", WayKind::button, false},
                               {"key", WayKind::key, false},
                               {"trigger", WayKind::trigger, false},
                               {"go", WayKind::trigger, true},
                               {"exit", WayKind::exit, false}};

// How far `at` is from the box, units.
float off_box(sh::Vec3f at, sh::Vec3f lo, sh::Vec3f hi) {
  const auto gap = [](float v, float l, float h) { return v < l ? l - v : v > h ? v - h : 0.0f; };
  const float x = gap(at.x, lo.x, hi.x), y = gap(at.y, lo.y, hi.y), z = gap(at.z, lo.z, hi.z);
  return std::sqrt(x * x + y * y + z * z);
}

// Where step `st` is: a button's own spot, anything else its box's middle.
sh::Vec3f spot_of(const Fighter& f, const WayStep& st) {
  if (st.button >= 0) return f.button_spots[static_cast<size_t>(st.button)].at;
  return (st.lo + st.hi) * 0.5f;
}

// Doors opened anew on the chart's word alone, none of them seen to lead to its stop (e4m2's
// button above its shaft: no way to it was seen till the door had stood open twice).
constexpr int kBlindTries = 3;
constexpr double kHeldUp_s = 10;  // a stop without a route this long looks for slime to wade

// Whether stop `k` of the chart is the way out of this visit (an exit named again further on is
// not yet).
bool chart_way_out(const WayThrough& w, size_t k) {
  const WayStep& st = w.steps[static_cast<size_t>(w.chart[k])];
  return way_exit(st) && !st.revisit && static_cast<int>(k) >= w.chart_out;
}

}  // namespace

std::vector<ChartStop> way_chart_read(std::string_view text, std::vector<std::string>& faults) {
  std::vector<ChartStop> out;
  std::istringstream in{std::string(text)};
  std::string line;
  for (int n = 1; std::getline(in, line); n++) {
    if (const size_t hash = line.find('#'); hash != std::string::npos) line.resize(hash);
    std::istringstream words(line);
    std::string word, more;
    if (!(words >> word)) continue;
    ChartStop stop;
    stop.line = n;
    bool known = false;
    for (const KindWord& k : kWords)
      if (word == k.word) {
        known = true;
        stop.kind = k.kind;
        stop.place = k.place;
      }
    const bool point = static_cast<bool>(words >> stop.at.x >> stop.at.y >> stop.at.z);
    if (!known || !point || (words >> more)) {
      faults.push_back("line " + std::to_string(n) + ": " +
                       (known ? "a stop takes three numbers" : "no stop is called '" + word + "'") +
                       "; write `button|key|trigger|go|exit <x> <y> <z>  # remark`");
      continue;
    }
    out.push_back(stop);
  }
  return out;
}

void way_chart_apply(WayThrough& w, const Fighter& f, const MapNav& nav,
                     const std::vector<ChartStop>& stops) {
  const sb::NavGraph& g = nav.graph;
  w.chart.clear();
  w.chart_at = w.chart_out = -1;
  for (const ChartStop& stop : stops) {
    int best = -1;
    float best_d = kStopNear;
    for (size_t k = 0; !stop.place && k < w.steps.size(); k++) {
      const WayStep& st = w.steps[k];
      // (A strip that takes him out of the map, on one he has come back to, is a way out by now.)
      const bool kind = stop.kind == WayKind::exit
                            ? way_exit(st)
                            : st.kind == stop.kind || (stop.kind == WayKind::trigger && st.leaves);
      if (!kind) continue;
      const float d =
          st.button >= 0 ? sh::length(spot_of(f, st) - stop.at) : off_box(stop.at, st.lo, st.hi);
      if (d < best_d) {
        best = static_cast<int>(k);
        best_d = d;
      }
    }
    // A way out the plan holds none for (or leaves alone: a secret level's) is no place to pass:
    // walked to, it is taken. hangar1's, its teleporter taken from the strip on its floor instead,
    // sent him back to space five seconds after he came from it.
    if (best < 0 && stop.kind == WayKind::exit) continue;
    if (best < 0) {
      // A place passed: a step of its own at the point.
      constexpr sh::Vec3f kWide{kPlaceWide, kPlaceWide, kPlaceWide};
      WayStep st;
      st.kind = WayKind::trigger;
      st.name = "place";
      st.lo = stop.at - kWide;
      st.hi = stop.at + kWide;
      float near = kPlaceBy;
      for (size_t n = 0; n < g.nodes.size(); n++) {
        const float d = sh::length(g.nodes[n].origin - stop.at);
        if (d < near) {
          st.node = static_cast<int32_t>(n);
          near = d;
        }
      }
      best = static_cast<int>(w.steps.size());
      w.steps.push_back(st);
    }
    w.chart.push_back(best);
  }
  // THE CHARTED WAY OUT of this visit: the first the chart names that he has not left by yet (a hub
  // names one for each time he comes through it, in order, the same one twice when he is to leave
  // by it twice: jail2's to jail3, before and after its console). It is the way on, whatever map it
  // leads to, and every other exit a way back, taken last: waste3's is to waste1, which he has
  // played, and he went back to waste2 for that.
  for (auto at = w.chart.begin(); at != w.chart.end() && w.chart_out < 0; ++at) {
    const WayStep& st = w.steps[static_cast<size_t>(*at)];
    if (st.kind == WayKind::exit && std::count(w.chart.begin(), at + 1, *at) > st.left_by)
      w.chart_out = static_cast<int>(at - w.chart.begin());
  }
  if (w.chart_out < 0) return;
  const int out = w.chart[static_cast<size_t>(w.chart_out)];
  for (size_t k = 0; k < w.steps.size(); k++)
    if (w.steps[k].kind == WayKind::exit) w.steps[k].revisit = static_cast<int>(k) != out;
  w.steps[static_cast<size_t>(out)].been_at = -1;
}

void way_chart_load(WayThrough& w, const Fighter& f, const MapNav& nav, const std::string& game,
                    const std::string& map, const std::string& from) {
  if (from == "off") return;
  std::string text{from.empty() ? built_in_way(game, map) : std::string_view{}};
  if (!from.empty()) {
    std::ifstream in(from + "/" + map + ".way", std::ios::binary);
    std::ostringstream all;
    if (in) all << in.rdbuf();
    text = all.str();
  }
  std::vector<std::string> faults;
  way_chart_apply(w, f, nav, way_chart_read(text, faults));
  if (!w.log) return;
  const std::string said = "  chart: " + map + ".way ";
  for (const std::string& fault : faults) w.log->push_back(said + fault);
}

bool way_chart_over(const WayThrough& w) {
  for (size_t k = 0; k < w.chart.size(); k++) {
    const WayStep& st = w.steps[static_cast<size_t>(w.chart[k])];
    if (chart_way_out(w, k)) return true;
    if (!st.done && !st.ever && !way_exit(st)) return false;
  }
  return false;
}

bool way_out_waited(WayThrough& w, double t) {
  constexpr double kChartOut_s = 60;
  const bool shut = w.complete && w.on_open_at < t && (way_chart_over(w) || w.chart_out >= 0);
  const bool was_busy = w.kind != WayKind::explore && w.kind != WayKind::exit;
  if (!shut)
    w.chart_shut_at = -1;
  else if (w.chart_shut_at < 0 || was_busy)
    w.chart_shut_at = t;
  return shut && t - w.chart_shut_at < kChartOut_s;
}

int way_chart_step(WayThrough& w, const Fighter& f, double t,
                   const std::function<bool(int, int32_t)>& leads,
                   const std::function<bool(int, int32_t)>& on) {
  const auto on_from = [&](size_t k) {  // the next stop past `k` not pressed yet, or the way out
    for (size_t j = k + 1; j < w.chart.size(); j++) {
      const WayStep& next = w.steps[static_cast<size_t>(w.chart[j])];
      if (!next.done && !next.ever && !next.again)
        return next.node >= 0 && w.search.reached(next.node) && (!on || on(w.chart[k], next.node));
    }
    return false;
  };
  for (size_t k = 0; k < w.chart.size(); k++) {
    WayStep& st = w.steps[static_cast<size_t>(w.chart[k])];
    // The stops past this visit's way out are the next visit's (way_chart_apply made it the way
    // on).
    if (st.kind == WayKind::exit && chart_way_out(w, k)) break;
    if (st.done || st.ever || way_exit(st)) continue;
    // One pressed before is no stop when the way on past it is open (e4m5: out of the pool by the
    // way out he went back the length of the map for the button of a door long behind him).
    if (st.again && on_from(k)) continue;
    const bool open = st.node >= 0 && w.search.reached(st.node);
    // A place he can no longer get to, the way on from it open, is behind him: he came by another
    // way (hangar2's hatch: down through the one beside it, then for good without a next stop).
    if (!open && way_place(st) && on_from(k)) {
      st.ever = true;
      continue;
    }
    if (w.log && (w.chart_at != static_cast<int>(k) || w.chart_open != open)) {
      char b[160];
      std::snprintf(b, sizeof b, "  chart: stop %zu of %zu at %.1f s: %s (node %d%s)", k + 1,
                    w.chart.size(), t, way_chart_line(f, st).c_str(), st.node,
                    open          ? ""
                    : st.node < 0 ? ", none by it"
                                  : ", no route yet");
      w.log->push_back(b);
    }
    w.chart_at = static_cast<int>(k);
    w.chart_open = open;
    if (!open) {
      // Shut by nothing but the bodies he goes round (`bodies_held`), with no way round them, the
      // way is theirs after all: tried again, shoved and shot through (lab's prisoner in the only
      // corridor to the blue lock: he took the exit back for want of anything else to do).
      w.bodies.clear();
      // The way there shut again since (e4m2's doorway, shot open once in passing long before he
      // had both keys; jail4's field before the data disc, on again as he fought across its
      // plate): the last such door before it is opened anew, when the way there is behind it
      // (e3m3's stop past a door the chart says nothing of: he shot another one open, came back for
      // the button, found the first shut again, and went to and fro till the time was out).
      for (size_t j = k; j-- > 0;) {
        WayStep& shut = w.steps[static_cast<size_t>(w.chart[j])];
        if (shut.kind != WayKind::button || shut.done || shut.button < 0 || shut.node < 0 ||
            !w.search.reached(shut.node))
          continue;
        // A button pressed by hand too, when its door alone is in the way (e4m5's, up for six
        // seconds: he had pressed it before the bridge past it was shot down, and went about the
        // map for minutes with the way behind it shut).
        const bool in_time = shut.flips || f.button_spots[static_cast<size_t>(shut.button)].in_time;
        const bool led = leads && leads(w.chart[j], st.node);
        if (!in_time && !led) continue;
        if (!in_time || (leads && !led)) {
          if (w.chart_blind != w.chart[k]) w.chart_blinds = 0;
          if (shut.ever && w.chart_blinds >= kBlindTries) continue;
          w.chart_blind = w.chart[k];
          w.chart_blinds += shut.ever ? 1 : 0;
        }
        shut.ever = false;
        return t < shut.left_until ? -1 : w.chart[j];
      }
      return -1;
    }
    // Never given up for good: the way on goes through it.
    if (st.left_until >= kWayForever) {
      st.left_until = t + kWayRetry_s;
      st.tries = 0;
    }
    return t < st.left_until ? -1 : w.chart[k];
  }
  return -1;
}

bool way_chart_shoots_next(const WayThrough& w, const std::function<bool(int)>& shot) {
  const auto at = static_cast<size_t>(w.chart_at);
  if (w.chart_at < 0 || at + 1 >= w.chart.size() || w.step != w.chart[at]) return false;
  const WayStep& next = w.steps[static_cast<size_t>(w.chart[at + 1])];
  return !next.done && !next.ever && shot(w.chart[at + 1]);
}

bool way_shoots_ahead(const WayThrough& w, const std::function<bool(int)>& shot) {
  const auto hit = [&](const std::string& target) {
    for (size_t n = 0; n < w.steps.size(); n++)
      if ((w.steps[n].done || w.steps[n].ever) && w.steps[n].target == target &&
          shot(static_cast<int>(n)))
        return true;
    return false;
  };
  for (size_t n = 0; n < w.steps.size(); n++)
    if (!w.steps[n].target.empty() && !w.steps[n].done && !w.steps[n].ever &&
        shot(static_cast<int>(n)) && !hit(w.steps[n].target))
      return true;
  return false;
}

bool way_chart_wades(WayThrough& w, const Fighter& f, const MapNav& nav, int32_t from, double t) {
  const NavGraph& g = nav.graph;
  const bool held = w.chart_at >= 0 && !w.chart_open && g.waded.empty() && !nav.wade_links.empty();
  if (!held || w.chart_held_at != w.chart_at) {
    w.chart_held_at = held ? w.chart_at : -1;
    w.chart_held = t;
    return false;
  }
  if (t - w.chart_held < kHeldUp_s || from < 0) return false;
  w.chart_held = t;  // looked into again only as long after
  const WayStep& stop = w.steps[static_cast<size_t>(w.chart[static_cast<size_t>(w.chart_at)])];
  if (stop.node < 0 || stop.done || stop.ever) return false;
  if (std::none_of(nav.wade_links.begin(), nav.wade_links.end(),
                   [&](const NavExtraLink& l) { return w.search.reached(l.from); }))
    return false;
  ge::ai::Search open;
  way_parts::reach_past(g, from, {}, w.node_door, f.bot.pilot.pilot.set.jumper, open, &w);
  way_parts::shut_crossings(w, w.barred, g.links.size());  // the plan's own again
  return !open.reached(stop.node);
}

std::string way_chart_line(const Fighter& f, const WayStep& st) {
  const char* word = way_place(st) ? "go" : nullptr;
  for (const KindWord& k : kWords)
    if (word == nullptr && (way_exit(st) ? k.kind == WayKind::exit : k.kind == st.kind))
      word = k.word;
  const sh::Vec3f at = spot_of(f, st);
  char b[96];
  std::snprintf(b, sizeof b, "%s %.0f %.0f %.0f", word ? word : way_kind_name(st.kind),
                static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z));
  return b;
}

}  // namespace ge::shooterbots
