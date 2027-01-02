// The sync's three kinds of evidence and the spans they confirm (sync.hpp).
//
// ge:summary Replay sync: offsets from server clocks, event chains and path fits; bends; spans
// ge:keywords replay-merge sync_views clock median events chain paths slide fit drift bends spans
// ge:skill replay
// ge:test tests/replay_sync_test.cpp
#include "replay/sync.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#include "replay/sync_events.hpp"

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
  // Fixes of one moment in order too: the sums below come out the same wherever they are sorted.
  std::sort(fixes.begin(), fixes.end(), [](const Fix& a, const Fix& b) {
    return a.local_ms != b.local_ms ? a.local_ms < b.local_ms : a.offset_ms < b.offset_ms;
  });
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

// The offset the events' fixes give: `settle`'s line, but level when what it climbs over the whole
// stretch is no more than two views may show one event apart.
void settle_events(std::vector<Fix>& fixes, const SyncOptions& o, ViewSync& s) {
  settle(fixes, s);
  const double climb =
      s.drift_ppm / 1e6 * static_cast<double>(fixes.back().local_ms - fixes.front().local_ms);
  if (climb > static_cast<double>(o.event_bin_ms) || climb < -static_cast<double>(o.event_bin_ms))
    return;
  std::vector<int64_t> offs;
  offs.reserve(fixes.size());
  for (const Fix& f : fixes) offs.push_back(f.offset_ms);
  s.drift_ppm = 0;
  s.offset_ms = median(offs);
  s.error_ms = std::max(offs.back() - s.offset_ms, s.offset_ms - offs.front());
}

// The fixes as bends, one for each `stretch_ms`; kept only when some lie further
// than `bend_ms` from the line. `s.error_ms` is then the worst fix's distance from the bends.
void bend(const std::vector<Fix>& fixes, int64_t stretch_ms, const SyncOptions& o, ViewSync& s) {
  std::vector<SyncBend> bends;
  int64_t off_line = 0;
  for (size_t i = 0; i < fixes.size();) {
    std::vector<int64_t> offs;
    int64_t sum = 0;
    const size_t first = i;
    do {
      offs.push_back(fixes[i].offset_ms);
      sum += fixes[i].local_ms - fixes[first].local_ms;
      i++;
    } while (i < fixes.size() && fixes[i].local_ms - fixes[first].local_ms < stretch_ms);
    const SyncBend b{fixes[first].local_ms + sum / static_cast<int64_t>(offs.size()), median(offs)};
    const int64_t off = to_timeline(s, b.local_ms) - b.local_ms - b.offset_ms;
    off_line = std::max(off_line, off < 0 ? -off : off);
    // Time never stands still or turns round: a bend that would make it is a stray fix.
    if (bends.empty() ||
        (b.local_ms > bends.back().local_ms &&
         b.local_ms + b.offset_ms > bends.back().local_ms + bends.back().offset_ms))
      bends.push_back(b);
  }
  if (off_line <= o.bend_ms) return;
  s.bends = std::move(bends);
  s.error_ms = 0;
  for (const Fix& f : fixes) {
    const int64_t off = to_timeline(s, f.local_ms) - f.local_ms - f.offset_ms;
    s.error_ms = std::max(s.error_ms, off < 0 ? -off : off);
  }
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

std::vector<SyncPoint> on_timeline(const std::vector<SyncPoint>& p, const ViewSync& s) {
  std::vector<SyncPoint> o = p;
  for (SyncPoint& q : o) q.local_ms = to_timeline(s, q.local_ms);
  return o;
}

// `mine` (in the view's own time), placed as `s` has it so far, slid against `theirs` (already on
// the timeline), a window at a time. A fit counts when the paths lie close at one offset and
// clearly apart a quarter of a second either side of it, which a player standing still never is.
void fit_paths(const std::vector<SyncPoint>& mine, const std::vector<SyncPoint>& theirs,
               float grain, const ViewSync& s, const SyncOptions& o, std::vector<Fit>& out) {
  // Coarse coordinates cannot lie nearer than their own grain allows.
  const double close = std::max(static_cast<double>(o.path_close), 4 * static_cast<double>(grain));
  const double close2 = close * close;
  const std::vector<SyncPoint> placed = on_timeline(mine, s);
  // Under an uneven clock a long window holds more than one offset, and the events already say
  // it to a few tenths of a second.
  const int64_t window = s.bends.empty() ? o.path_window_ms : o.path_window_ms * 3 / 10;
  const int64_t widest = s.bends.empty() ? o.path_search_ms : o.path_search_ms * 3 / 10;
  for (size_t lo = 0; lo < mine.size();) {
    size_t hi = lo;
    while (hi < mine.size() && mine[hi].local_ms - mine[lo].local_ms < window) hi++;
    if (hi - lo >= 8) {
      int64_t best = 0;  // from where `s` puts it
      double cost = -1;
      for (const int64_t step : {int64_t{50}, int64_t{5}, int64_t{1}}) {
        const int64_t centre = cost < 0 ? 0 : best;
        const int64_t reach = step == 50 ? widest : step * 10;
        for (int64_t d = centre - reach; d <= centre + reach; d += step) {
          const double c = apart(placed, lo, hi, theirs, d);
          if (c >= 0 && (cost < 0 || c < cost)) {
            cost = c;
            best = d;
          }
        }
        if (cost < 0) break;
      }
      if (cost >= 0 && cost <= close2) {
        const double before = apart(placed, lo, hi, theirs, best - 250);
        const double after = apart(placed, lo, hi, theirs, best + 250);
        const double floor = std::max(close2, 4 * cost);
        if (before >= floor && after >= floor) {
          // Half the confidence for a fit at all, the rest for how near the paths lie.
          const float near = 1 - static_cast<float>(cost / close2);
          const int64_t from = mine[lo].local_ms, to = mine[hi - 1].local_ms;
          const int64_t mid = from + (to - from) / 2;
          out.push_back({from, to, to_timeline(s, mid) - mid + best, 0.5F + 0.5F * near});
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

// How long a stretch of an uneven clock one bend stands for: events show up to a tenth of a second
// late and want a few together; a fitted path is right by itself.
constexpr int64_t kHeardMs = 5000;
constexpr int64_t kFittedMs = 2000;

// One view placed by the chain `c` of events it shares with `views[by]`, then refined by the
// players both it and a placed view saw.
void place_by_events(std::span<const ViewTimeline> views, size_t pick, const Chain& c, size_t by,
                     const SyncOptions& o, std::vector<ViewSync>& out) {
  const ViewTimeline& v = views[pick];
  ViewSync& s = out[pick];
  s = {};
  s.placed = true;
  s.method = SyncMethod::events;
  s.evidence = static_cast<int>(c.events.size());
  std::vector<Fix> heard;
  heard.reserve(c.events.size());
  for (const Shared& e : c.events)
    heard.push_back({e.mine_ms, to_timeline(out[by], e.theirs_ms) - e.mine_ms});
  settle_events(heard, o, s);
  bend(heard, kHeardMs, o, s);

  // Players seen twice: this view's own player in a placed view, and a placed view's own player
  // in this one.
  std::vector<Fit> fits;
  const auto fit = [&](size_t j, int32_t player) {
    if (player < 0) return;
    const SyncPath* mine = path_of(v, player);
    const SyncPath* theirs = path_of(views[j], player);
    if (mine && theirs)
      fit_paths(mine->points, on_timeline(theirs->points, out[j]),
                std::max(mine->step, theirs->step), s, o, fits);
  };
  for (size_t j = 0; j < views.size(); j++) {
    if (j == pick || !out[j].placed) continue;
    fit(j, v.player);
    fit(j, views[j].player);
  }
  if (!fits.empty()) {
    std::vector<Fix> fixes;
    fixes.reserve(fits.size());
    for (const Fit& f : fits) fixes.push_back({(f.from_ms + f.to_ms) / 2, f.offset_ms});
    std::sort(fixes.begin(), fixes.end(),
              [](const Fix& a, const Fix& b) { return a.local_ms < b.local_ms; });
    if (!s.bends.empty()) {
      // Where no path was fitted the events alone say how the clock ran.
      std::vector<Fix> all = fixes;
      for (const Fix& h : heard) {
        const auto near = std::lower_bound(fixes.begin(), fixes.end(), h.local_ms - o.confirm_ms,
                                           [](const Fix& f, int64_t t) { return f.local_ms < t; });
        if (near == fixes.end() || near->local_ms > h.local_ms + o.confirm_ms) all.push_back(h);
      }
      s.bends.clear();
      settle(all, s);
      bend(all, kFittedMs, o, s);
    } else {
      settle(fixes, s);
    }
    s.method = SyncMethod::paths;
    s.evidence = static_cast<int>(fits.size());
  }

  // More moments agreeing, more sure: from 0.6 at the least allowed to 0.9.
  const float extra =
      static_cast<float>(c.moments - o.min_event_pairs) / static_cast<float>(2 * o.min_event_pairs);
  const float sure = 0.6F + 0.3F * std::min(1.0F, extra);
  for (const Fix& h : heard)
    s.spans.push_back(around(v, s, h.local_ms, h.local_ms, o.confirm_ms, sure, SyncMethod::events));
  for (const Fit& f : fits)
    s.spans.push_back(around(v, s, f.from_ms, f.to_ms, 0, f.confidence, SyncMethod::paths));
  flatten(s.spans);
}

// Every unplaced view that is of a placed one's match placed, the one with the most evidence
// first. A view left over gets the reason.
int place_the_rest(std::span<const ViewTimeline> views, const std::vector<Telling>& told,
                   const SyncOptions& o, std::vector<ViewSync>& out) {
  // Each unplaced view's best chain with a placed one; only a newly placed view can better it.
  std::vector<Chain> best(views.size());
  std::vector<size_t> with(views.size(), 0);
  std::vector<bool> tried(views.size(), false);
  const auto joins = [&](const Chain& c) {
    return c.moments >= o.min_event_pairs && c.same_match();
  };
  int placed = 0;
  for (;;) {
    for (size_t j = 0; j < views.size(); j++) {
      if (!out[j].placed || tried[j]) continue;
      tried[j] = true;
      for (size_t i = 0; i < views.size(); i++) {
        if (out[i].placed) continue;
        Chain c = follow(views[i], told[i], views[j], told[j], o.event_bin_ms);
        if (joins(c) != joins(best[i]) ? !joins(c) : c.moments <= best[i].moments) continue;
        best[i] = std::move(c);
        with[i] = j;
      }
    }
    size_t pick = views.size();
    for (size_t i = 0; i < views.size(); i++)
      if (!out[i].placed && joins(best[i]) &&
          (pick == views.size() || best[i].moments > best[pick].moments))
        pick = i;
    if (pick == views.size()) break;
    place_by_events(views, pick, best[pick], with[pick], o, out);
    placed++;
  }
  for (size_t i = 0; i < views.size(); i++) {
    if (out[i].placed) continue;
    const Chain& c = best[i];
    out[i].note = c.moments < o.min_event_pairs
                      ? "it shares " + std::to_string(c.moments) +
                            " events with the placed views; " + std::to_string(o.min_event_pairs) +
                            " are needed"
                      : "it is of another match: of " + std::to_string(c.needed) +
                            " moments both had to see only " + std::to_string(c.moments) + " agree";
  }
  return placed;
}

// Of the views placed by a server's clock, those of the base's match kept and the rest taken off
// the timeline: clocks of two servers, or of two matches on one, read alike and say nothing of
// each other. A view stays when it shares what both it and one that stays had to see; or, with too
// little to hold it to, when it lies no more than a minute from one that stays (a match recorded by
// two players in turn). Returns how many stay.
int part_matches(std::span<const ViewTimeline> views, const std::vector<Telling>& told, size_t base,
                 std::vector<ViewSync>& out) {
  constexpr int kEnough = 10;  // moments both had to see, for their absence to tell
  constexpr int64_t kNearMs = 60000;
  enum class Tie : uint8_t { none, near, other, same };  // a later one overrules
  const auto tie = [&](size_t i, size_t j) {
    const Chain c = hold(views[i], told[i], out[i], views[j], told[j], out[j]);
    if (c.needed >= kEnough) return c.same_match() ? Tie::same : Tie::other;
    const int64_t from =
        std::max(to_timeline(out[i], views[i].start_ms), to_timeline(out[j], views[j].start_ms));
    const int64_t to =
        std::min(to_timeline(out[i], views[i].end_ms), to_timeline(out[j], views[j].end_ms));
    return from - to <= kNearMs ? Tie::near : Tie::none;
  };
  std::vector<Tie> best(views.size(), Tie::none);  // each view's tie to those that stay
  std::vector<bool> stays(views.size(), false);
  int count = 0;
  for (size_t next = base; next < views.size();) {
    stays[next] = true;
    count++;
    size_t same = views.size(), near = views.size();
    for (size_t i = views.size(); i-- > 0;) {
      if (stays[i] || !out[i].placed) continue;
      best[i] = std::max(best[i], tie(i, next));
      if (best[i] == Tie::same) same = i;
      if (best[i] == Tie::near) near = i;
    }
    next = same < views.size() ? same : near;
  }
  for (size_t i = 0; i < views.size(); i++)
    if (!stays[i]) out[i] = {};
  return count;
}

}  // namespace

int64_t to_timeline(const ViewSync& s, int64_t local_ms) {
  if (s.bends.empty())
    return local_ms + s.offset_ms + rounded(s.drift_ppm * static_cast<double>(local_ms) / 1e6);
  const auto hi = std::lower_bound(s.bends.begin(), s.bends.end(), local_ms,
                                   [](const SyncBend& b, int64_t t) { return b.local_ms < t; });
  if (hi == s.bends.begin()) return local_ms + hi->offset_ms;
  const SyncBend& lo = *(hi - 1);
  if (hi == s.bends.end()) return local_ms + lo.offset_ms;
  const double u =
      static_cast<double>(local_ms - lo.local_ms) / static_cast<double>(hi->local_ms - lo.local_ms);
  return local_ms + lo.offset_ms + rounded(u * static_cast<double>(hi->offset_ms - lo.offset_ms));
}

int64_t to_local(const ViewSync& s, int64_t timeline_ms) {
  if (s.bends.empty())
    return rounded(static_cast<double>(timeline_ms - s.offset_ms) / (1 + s.drift_ppm / 1e6));
  const auto hi =
      std::lower_bound(s.bends.begin(), s.bends.end(), timeline_ms,
                       [](const SyncBend& b, int64_t t) { return b.local_ms + b.offset_ms < t; });
  if (hi == s.bends.begin()) return timeline_ms - hi->offset_ms;
  const SyncBend& lo = *(hi - 1);
  if (hi == s.bends.end()) return timeline_ms - lo.offset_ms;
  const int64_t from = lo.local_ms + lo.offset_ms, to = hi->local_ms + hi->offset_ms;
  const double u = static_cast<double>(timeline_ms - from) / static_cast<double>(to - from);
  return lo.local_ms + rounded(u * static_cast<double>(hi->local_ms - lo.local_ms));
}

bool sync_views(std::span<const ViewTimeline> views, const SyncOptions& o,
                std::vector<ViewSync>& out) {
  out.assign(views.size(), {});
  if (views.empty()) return false;
  std::vector<Telling> told;
  told.reserve(views.size());
  for (const ViewTimeline& v : views) told.push_back(telling(v));

  // The view whose match this is: the first, unless no other view is of its match.
  std::vector<ViewSync> first;
  for (size_t base = 0; base < views.size(); base++) {
    std::vector<ViewSync> s(views.size());
    bool any = false;
    for (size_t i = 0; i < views.size(); i++) any = place_by_clock(views[i], o, s[i]) || any;
    int placed = 0;
    if (any) {
      if (!s[base].placed) continue;  // the timeline is a clock this view does not have
      placed = part_matches(views, told, base, s);
    } else {
      s[base].placed = true;
      s[base].note = "the timeline is this view's own time";
      s[base].spans.push_back({views[base].start_ms, views[base].end_ms, 1, SyncMethod::none});
      placed = 1;
    }
    placed += place_the_rest(views, told, o, s);
    if (placed > 1) {
      out = std::move(s);
      return true;
    }
    if (first.empty()) first = std::move(s);
  }
  out = std::move(first);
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
