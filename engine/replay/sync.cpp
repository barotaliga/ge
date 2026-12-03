// The sync's three kinds of evidence and the spans they confirm (sync.hpp).
//
// ge:summary Replay sync: offsets from server clocks, event votes and path fits; drift; spans
// ge:keywords replay-merge sync_views clock median events vote paths slide fit drift spans
// ge:skill replay
// ge:test tests/replay_sync_test.cpp
#include "replay/sync.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace ge::replay {

namespace {

int64_t rounded(double v) { return static_cast<int64_t>(v + (v >= 0 ? 0.5 : -0.5)); }

int64_t median(std::vector<int64_t>& v) {
  std::sort(v.begin(), v.end());
  return v[v.size() / 2];
}

// One measured offset at a moment of the view's own time.
struct Fix {
  int64_t local_ms = 0;
  int64_t offset_ms = 0;
};

// The offset and the drift the fixes agree on: the median alone when they are few or close
// together in time, else a line through them. `error` is the worst fix's distance from it.
void settle(std::vector<Fix>& fixes, ViewSync& s) {
  std::sort(fixes.begin(), fixes.end(),
            [](const Fix& a, const Fix& b) { return a.local_ms < b.local_ms; });
  double slope = 0;
  const int64_t reach = fixes.back().local_ms - fixes.front().local_ms;
  if (fixes.size() >= 4 && reach >= 60000) {
    double mt = 0, mo = 0;
    for (const Fix& f : fixes) {
      mt += static_cast<double>(f.local_ms);
      mo += static_cast<double>(f.offset_ms);
    }
    mt /= static_cast<double>(fixes.size());
    mo /= static_cast<double>(fixes.size());
    double num = 0, den = 0;
    for (const Fix& f : fixes) {
      const double dt = static_cast<double>(f.local_ms) - mt;
      num += dt * (static_cast<double>(f.offset_ms) - mo);
      den += dt * dt;
    }
    if (den > 0) slope = num / den;
    // Under a part in a million is the fixes' own grain (whole milliseconds), not a drift.
    if (slope * 1e6 < 1 && slope * 1e6 > -1) slope = 0;
  }
  std::vector<int64_t> rest;
  rest.reserve(fixes.size());
  for (const Fix& f : fixes)
    rest.push_back(f.offset_ms - rounded(slope * static_cast<double>(f.local_ms)));
  s.drift_ppm = slope * 1e6;
  s.offset_ms = median(rest);
  s.error_ms = 0;
  for (const Fix& f : fixes) {
    const int64_t off = to_timeline(s, f.local_ms) - f.local_ms - f.offset_ms;
    s.error_ms = std::max(s.error_ms, off < 0 ? -off : off);
  }
}

// Overlapping spans flattened: each stretch keeps the surest evidence over it.
void flatten(std::vector<SyncSpan>& spans) {
  std::vector<int64_t> cuts;
  for (const SyncSpan& s : spans) {
    cuts.push_back(s.from_ms);
    cuts.push_back(s.to_ms);
  }
  std::sort(cuts.begin(), cuts.end());
  cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
  std::vector<SyncSpan> out;
  for (size_t i = 0; i + 1 < cuts.size(); i++) {
    SyncSpan best{cuts[i], cuts[i + 1], 0, SyncMethod::none};
    for (const SyncSpan& s : spans)
      if (s.from_ms <= cuts[i] && s.to_ms >= cuts[i + 1] && s.confidence > best.confidence) {
        best.confidence = s.confidence;
        best.method = s.method;
      }
    if (best.confidence <= 0) continue;
    if (!out.empty() && out.back().to_ms == best.from_ms && out.back().method == best.method &&
        out.back().confidence == best.confidence)
      out.back().to_ms = best.to_ms;
    else
      out.push_back(best);
  }
  spans = std::move(out);
}

// A span round a piece of evidence at `local_ms`, kept inside what the view covers.
SyncSpan around(const ViewTimeline& v, const ViewSync& s, int64_t from_local, int64_t to_local,
                int64_t confirm_ms, float confidence, SyncMethod method) {
  const int64_t a = std::max(v.start_ms, from_local - confirm_ms);
  const int64_t b = std::min(v.end_ms, to_local + confirm_ms);
  return {to_timeline(s, a), to_timeline(s, std::max(a, b)), confidence, method};
}

bool place_by_clock(const ViewTimeline& v, const SyncOptions& o, ViewSync& s) {
  if (v.clock.empty()) return false;
  std::vector<Fix> fixes;
  fixes.reserve(v.clock.size());
  for (const SyncClock& c : v.clock) fixes.push_back({c.local_ms, c.server_ms - c.local_ms});
  settle(fixes, s);
  s.placed = true;
  s.method = SyncMethod::clock;
  s.evidence = static_cast<int>(fixes.size());
  // Samples close together confirm the whole stretch between them.
  size_t first = 0;
  for (size_t i = 1; i <= fixes.size(); i++) {
    if (i < fixes.size() && fixes[i].local_ms - fixes[i - 1].local_ms <= 2 * o.confirm_ms) continue;
    s.spans.push_back(around(v, s, fixes[first].local_ms, fixes[i - 1].local_ms, o.confirm_ms, 1,
                             SyncMethod::clock));
    first = i;
  }
  flatten(s.spans);
  return true;
}

// The events of the placed views, on the timeline.
struct Seen {
  uint64_t key = 0;
  int64_t timeline_ms = 0;
};

// The offset most pairs of equal keys agree on.
struct Vote {
  int support = 0;  // the view's events in the winning window
  int rival = 0;    // the most any other offset gathered
  int64_t offset_ms = 0;
  int64_t spread_ms = 0;
  std::vector<int64_t> at;  // the view's own times of the events that agreed
};

Vote vote(const ViewTimeline& v, const std::vector<Seen>& seen, const SyncOptions& o) {
  struct Pair {
    int64_t offset_ms;
    int64_t local_ms;
    size_t event;
  };
  std::vector<Pair> pairs;
  for (size_t e = 0; e < v.events.size(); e++) {
    const auto range = std::equal_range(seen.begin(), seen.end(), Seen{v.events[e].key, 0},
                                        [](const Seen& a, const Seen& b) { return a.key < b.key; });
    for (auto it = range.first; it != range.second; ++it)
      pairs.push_back({it->timeline_ms - v.events[e].local_ms, v.events[e].local_ms, e});
  }
  std::sort(pairs.begin(), pairs.end(),
            [](const Pair& a, const Pair& b) { return a.offset_ms < b.offset_ms; });
  // The window of `event_bin_ms` holding the most of the view's events (an event counts once).
  const auto count = [&](size_t lo, size_t hi) {
    std::vector<size_t> ev;
    for (size_t i = lo; i < hi; i++) ev.push_back(pairs[i].event);
    std::sort(ev.begin(), ev.end());
    return static_cast<int>(std::unique(ev.begin(), ev.end()) - ev.begin());
  };
  Vote best;
  size_t best_lo = 0, best_hi = 0;
  for (size_t lo = 0, hi = 0; lo < pairs.size(); lo++) {
    while (hi < pairs.size() && pairs[hi].offset_ms - pairs[lo].offset_ms <= o.event_bin_ms) hi++;
    const int n = count(lo, hi);
    if (n > best.support) {
      best.support = n;
      best_lo = lo;
      best_hi = hi;
    }
  }
  if (best.support == 0) return best;
  for (size_t lo = 0, hi = 0; lo < pairs.size(); lo++) {
    while (hi < pairs.size() && pairs[hi].offset_ms - pairs[lo].offset_ms <= o.event_bin_ms) hi++;
    // A rival is a window clear of the winner's.
    if (hi <= best_lo || lo >= best_hi) best.rival = std::max(best.rival, count(lo, hi));
  }
  std::vector<int64_t> offs;
  for (size_t i = best_lo; i < best_hi; i++) {
    offs.push_back(pairs[i].offset_ms);
    best.at.push_back(pairs[i].local_ms);
  }
  best.spread_ms = pairs[best_hi - 1].offset_ms - pairs[best_lo].offset_ms;
  best.offset_ms = median(offs);
  std::sort(best.at.begin(), best.at.end());
  best.at.erase(std::unique(best.at.begin(), best.at.end()), best.at.end());
  return best;
}

// A path's place at `t`, when the path was seen near enough to that moment to say.
bool at(const std::vector<SyncPoint>& p, int64_t t, double& x, double& y, double& z) {
  const auto hi = std::lower_bound(p.begin(), p.end(), t,
                                   [](const SyncPoint& a, int64_t b) { return a.local_ms < b; });
  if (hi == p.end() || hi == p.begin()) {
    if (hi != p.end() && hi->local_ms == t) {
      x = hi->x, y = hi->y, z = hi->z;
      return true;
    }
    return false;
  }
  const auto lo = hi - 1;
  const int64_t gap = hi->local_ms - lo->local_ms;
  if (gap > kSyncPathBreakMs) return false;  // not seen in between
  const double u = gap > 0 ? static_cast<double>(t - lo->local_ms) / static_cast<double>(gap) : 0;
  x = lo->x + (hi->x - lo->x) * u;
  y = lo->y + (hi->y - lo->y) * u;
  z = lo->z + (hi->z - lo->z) * u;
  return true;
}

// How far apart the two paths lie when `b` is read `shift` later than `a`'s points [lo, hi): the
// mean squared distance, or a negative number when too little of the stretch is seen in both.
double apart(const std::vector<SyncPoint>& a, size_t lo, size_t hi, const std::vector<SyncPoint>& b,
             int64_t shift) {
  double sum = 0;
  size_t n = 0;
  for (size_t i = lo; i < hi; i++) {
    double x, y, z;
    if (!at(b, a[i].local_ms + shift, x, y, z)) continue;
    const double dx = a[i].x - x, dy = a[i].y - y, dz = a[i].z - z;
    sum += dx * dx + dy * dy + dz * dz;
    n++;
  }
  if (n < 8 || n * 4 < (hi - lo) * 3) return -1;
  return sum / static_cast<double>(n);
}

// One fit of a stretch of path.
struct Fit {
  int64_t from_ms = 0, to_ms = 0;  // the stretch, in the view's own time
  int64_t offset_ms = 0;
  float confidence = 0;
};

// `mine` (in the view's own time) slid against `theirs` (already on the timeline) round the
// offset `guess`, a window at a time. A fit counts when the paths lie close at one offset and
// clearly apart a quarter of a second either side of it, which a player standing still never is.
void fit_paths(const std::vector<SyncPoint>& mine, const std::vector<SyncPoint>& theirs,
               float grain, int64_t guess, const SyncOptions& o, std::vector<Fit>& out) {
  // Coarse coordinates cannot lie nearer than their own grain allows.
  const double close = std::max(static_cast<double>(o.path_close), 4 * static_cast<double>(grain));
  const double close2 = close * close;
  for (size_t lo = 0; lo < mine.size();) {
    size_t hi = lo;
    while (hi < mine.size() && mine[hi].local_ms - mine[lo].local_ms < o.path_window_ms) hi++;
    if (hi - lo >= 8) {
      int64_t best = guess;
      double cost = -1;
      for (const int64_t step : {int64_t{50}, int64_t{5}, int64_t{1}}) {
        const int64_t centre = cost < 0 ? guess : best;
        const int64_t reach = step == 50 ? o.path_search_ms : step * 10;
        for (int64_t d = centre - reach; d <= centre + reach; d += step) {
          const double c = apart(mine, lo, hi, theirs, d);
          if (c >= 0 && (cost < 0 || c < cost)) {
            cost = c;
            best = d;
          }
        }
        if (cost < 0) break;
      }
      if (cost >= 0 && cost <= close2) {
        const double before = apart(mine, lo, hi, theirs, best - 250);
        const double after = apart(mine, lo, hi, theirs, best + 250);
        const double floor = std::max(close2, 4 * cost);
        if (before >= floor && after >= floor) {
          // Half the confidence for a fit at all, the rest for how near the paths lie.
          const float near = 1 - static_cast<float>(cost / close2);
          out.push_back({mine[lo].local_ms, mine[hi - 1].local_ms, best, 0.5F + 0.5F * near});
        }
      }
    }
    lo = hi > lo ? hi : lo + 1;
  }
}

const SyncPath* path_of(const ViewTimeline& v, int32_t player) {
  for (const SyncPath& p : v.paths)
    if (p.player == player && !p.points.empty()) return &p;
  return nullptr;
}

std::vector<SyncPoint> on_timeline(const std::vector<SyncPoint>& p, const ViewSync& s) {
  std::vector<SyncPoint> o = p;
  for (SyncPoint& q : o) q.local_ms = to_timeline(s, q.local_ms);
  return o;
}

}  // namespace

int64_t to_timeline(const ViewSync& s, int64_t local_ms) {
  return local_ms + s.offset_ms + rounded(s.drift_ppm * static_cast<double>(local_ms) / 1e6);
}

bool sync_views(std::span<const ViewTimeline> views, const SyncOptions& o,
                std::vector<ViewSync>& out) {
  out.assign(views.size(), {});
  if (views.empty()) return false;
  bool any = false;
  for (size_t i = 0; i < views.size(); i++) any = place_by_clock(views[i], o, out[i]) || any;
  if (!any) {
    // No view carries the server's clock: the first view's own time is the timeline.
    out[0].placed = true;
    out[0].note = "the timeline is this view's own time";
    out[0].spans.push_back({views[0].start_ms, views[0].end_ms, 1, SyncMethod::none});
  }
  for (;;) {
    std::vector<Seen> seen;
    for (size_t i = 0; i < views.size(); i++)
      if (out[i].placed)
        for (const SyncEvent& e : views[i].events)
          seen.push_back({e.key, to_timeline(out[i], e.local_ms)});
    std::sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) {
      return a.key != b.key ? a.key < b.key : a.timeline_ms < b.timeline_ms;
    });
    size_t pick = views.size();
    Vote won;
    for (size_t i = 0; i < views.size(); i++) {
      if (out[i].placed) continue;
      Vote v = vote(views[i], seen, o);
      const bool clear = v.support >= o.min_event_pairs && v.support >= 2 * v.rival;
      if (!clear) {
        out[i].note =
            v.support < o.min_event_pairs
                ? "it shares " + std::to_string(v.support) + " events with the placed views; " +
                      std::to_string(o.min_event_pairs) + " are needed"
                : "its events fit two offsets about as well (" + std::to_string(v.support) +
                      " against " + std::to_string(v.rival) + ")";
        continue;
      }
      if (v.support > won.support) {
        won = std::move(v);
        pick = i;
      }
    }
    if (pick == views.size()) break;
    const ViewTimeline& v = views[pick];
    ViewSync& s = out[pick];
    s = {};
    s.placed = true;
    s.method = SyncMethod::events;
    s.evidence = won.support;
    s.offset_ms = won.offset_ms;
    s.error_ms = (won.spread_ms + 1) / 2;
    // More agreeing events, more sure: from 0.6 at the least allowed to 0.9.
    const float extra = static_cast<float>(won.support - o.min_event_pairs) /
                        static_cast<float>(2 * o.min_event_pairs);
    const float sure = 0.6F + 0.3F * std::min(1.0F, extra);
    for (const int64_t t : won.at)
      s.spans.push_back(around(v, s, t, t, o.confirm_ms, sure, SyncMethod::events));

    // Players seen twice: this view's own player in a placed view, and a placed view's own
    // player in this one.
    std::vector<Fit> fits;
    for (size_t j = 0; j < views.size(); j++) {
      if (j == pick || !out[j].placed) continue;
      if (v.player >= 0)
        if (const auto* mine = path_of(v, v.player))
          if (const auto* theirs = path_of(views[j], v.player))
            fit_paths(mine->points, on_timeline(theirs->points, out[j]),
                      std::max(mine->step, theirs->step), s.offset_ms, o, fits);
      if (views[j].player >= 0)
        if (const auto* mine = path_of(v, views[j].player))
          if (const auto* theirs = path_of(views[j], views[j].player))
            fit_paths(mine->points, on_timeline(theirs->points, out[j]),
                      std::max(mine->step, theirs->step), s.offset_ms, o, fits);
    }
    if (!fits.empty()) {
      std::vector<Fix> fixes;
      fixes.reserve(fits.size());
      for (const Fit& f : fits) fixes.push_back({(f.from_ms + f.to_ms) / 2, f.offset_ms});
      settle(fixes, s);
      s.method = SyncMethod::paths;
      s.evidence = static_cast<int>(fits.size());
      // The event spans again at the refined offset, then the fitted stretches over them.
      s.spans.clear();
      for (const int64_t t : won.at)
        s.spans.push_back(around(v, s, t, t, o.confirm_ms, sure, SyncMethod::events));
      for (const Fit& f : fits)
        s.spans.push_back(around(v, s, f.from_ms, f.to_ms, 0, f.confidence, SyncMethod::paths));
    }
    flatten(s.spans);
  }
  return true;
}

float confidence_at(const ViewSync& s, int64_t timeline_ms) {
  if (!s.placed) return 0;
  for (const SyncSpan& p : s.spans)
    if (timeline_ms >= p.from_ms && timeline_ms < p.to_ms) return p.confidence;
  return 0;
}

bool can_switch(const ViewSync& from, const ViewSync& to, int64_t timeline_ms, float floor) {
  return confidence_at(from, timeline_ms) >= floor && confidence_at(to, timeline_ms) >= floor;
}

}  // namespace ge::replay
