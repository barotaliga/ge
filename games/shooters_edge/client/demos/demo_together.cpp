// The demos of one match joined and moved between (demo_together.hpp).
//
// ge:summary Several players' demos of one match read through, placed on the match's clock, and
// ge:summary one view left for another
// ge:keywords demo-together join_demos joined-match multi-view pov switch-view match-clock
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_together_test.cpp
#include "shooters_edge/client/demos/demo_together.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <thread>
#include <utility>

#include "shooters_edge/client/demos/demo_highlights.hpp"

namespace shooters_edge::client {

namespace {

namespace rp = ge::replay;

// Snapshots this far apart: a view is taken up after reading at most so much of it.
constexpr double kSnapS = 30;
// The timeline and the level's time parted by more than this: a new corner.
constexpr double kCornerS = 0.02;

double seconds(int64_t ms) { return static_cast<double>(ms) / 1000; }

// `v` read through to its end: its levels' corners and names, and its snapshots.
bool read_through(TogetherView& v, const std::atomic<bool>& stop, std::string& error) {
  Timedemo& t = v.run;
  t.demo = t.start;
  t.snap_every_s = kSnapS;
  size_t at = 0;
  double began = 0;
  int64_t last_ms = 0;
  TogetherLevel* on = nullptr;
  for (;;) {
    if (stop) return false;
    const TimedemoStep step = timedemo_step(t, error);
    if (step == TimedemoStep::error) return false;
    if (step == TimedemoStep::end) break;
    const DemoState& s = t.demo.state;
    if (step == TimedemoStep::new_level) {
      // The marks leave out a level with no frame of play: each is the next of its map.
      size_t next = at;
      while (next < v.levels.size() && v.levels[next].map != s.map) next++;
      on = next < v.levels.size() ? &v.levels[next] : nullptr;
      if (on != nullptr) at = next + 1;
      began = s.time;
      last_ms = 0;
    }
    if (on == nullptr) continue;
    if (level_starts_at(s.time, began, last_ms)) {
      began = s.time;
      on->corners.clear();
    }
    const double local = s.time - began;
    const auto ms = static_cast<int64_t>(std::llround(local * 1000));
    if (ms < last_ms) continue;
    last_ms = ms;
    const auto& corners = on->corners;
    if (corners.empty() || std::abs((t.timeline.t - corners.back().line_s) -
                                    (local - corners.back().local_s)) > kCornerS)
      on->corners.push_back({local, t.timeline.t});
    const auto slot = static_cast<size_t>(on->slot);
    if (on->slot >= 0 && slot < s.names.size() && !s.names[slot].empty())
      on->player = player_name(s.names, on->slot);
  }
  return true;
}

// One file as its own thread left it.
struct ReadFile {
  bool ok = false;
  std::string why;
  TogetherView view;
  std::vector<rp::ViewTimeline> marks;  // one a level of the view
};

// Threads that are waited for where they go out of scope. (std::jthread does the
// same, but Apple's standard library lacks it.)
struct Helpers {
  std::vector<std::thread> threads;
  Helpers() = default;
  Helpers(const Helpers&) = delete;
  Helpers& operator=(const Helpers&) = delete;
  ~Helpers() {
    for (std::thread& t : threads) t.join();
  }
};

constexpr size_t kReadAtOnce = 3;  // files: the match being watched keeps the rest of the machine

void read_file(TogetherFile f, const ClientModule* module, const std::atomic<bool>& stop,
               ReadFile& out) {
  TogetherView& v = out.view;
  v.name = std::move(f.name);
  std::vector<ViewMarks> levels;
  if (!demo_timelines(f.bytes, levels, out.why) ||
      !open_demo(std::move(f.bytes), v.run.start, out.why, module))
    return;
  v.run.start.series.reset();
  v.run.active = true;
  v.run.name = v.run.found = v.name;
  for (const ViewMarks& l : levels) {
    v.levels.push_back({.map = l.map,
                        .slot = l.player,
                        .player = {},
                        .start_ms = l.start_ms,
                        .end_ms = l.end_ms,
                        .sync = {},
                        .level = -1,
                        .corners = {}});
    out.marks.push_back(view_timeline(l));
  }
  out.ok = read_through(v, stop, out.why) && scan_demo(v.run.start, v.scan, out.why);
}

// Which of `v`'s levels its timeline is in at `line_s`: the last begun by then.
const TogetherLevel* level_at_line(const TogetherView& v, double line_s) {
  const TogetherLevel* on = nullptr;
  for (const TogetherLevel& l : v.levels) {
    if (l.corners.empty()) continue;
    if (on != nullptr && l.corners.front().line_s > line_s + 1e-6) break;
    on = &l;
  }
  return on;
}

// The match's level `match_s` is in: the last begun by then.
int level_at(const Together& m, double match_s) {
  int on = m.levels.empty() ? -1 : 0;
  for (size_t i = 1; i < m.levels.size(); i++)
    if (m.levels[i].from_s <= match_s) on = static_cast<int>(i);
  return on;
}

// Where `l` begins and ends on the match's clock, s.
std::pair<double, double> span_of(const Together& m, const TogetherLevel& l) {
  const TogetherSpan& at = m.levels[static_cast<size_t>(l.level)];
  const auto place = [&](int64_t local_ms) {
    return at.from_s + seconds(rp::to_timeline(l.sync, local_ms) - at.origin_ms);
  };
  return {place(l.start_ms), place(l.end_ms)};
}

// The level of `view` whose recording was running at `match_s`; null when none was.
const TogetherLevel* running(const Together& m, int view, double match_s) {
  if (view < 0 || static_cast<size_t>(view) >= m.views.size()) return nullptr;
  const int level = level_at(m, match_s);
  constexpr double kEdgeS = 0.05;  // a frame's rounding at either end
  for (const TogetherLevel& l : m.views[static_cast<size_t>(view)].levels) {
    if (l.level < 0 || l.level != level || l.corners.empty()) continue;
    const auto [from, to] = span_of(m, l);
    if (match_s >= from - kEdgeS && match_s <= to + kEdgeS) return &l;
  }
  return nullptr;
}

bool has_left(const Together& m, int view, double match_s) {
  const TogetherLevel* l = running(m, view, match_s);
  return l != nullptr && span_of(m, *l).second - match_s >= kTogetherLeastS;
}

// Whether what was made for the models `now` serves `next`: the same, one perhaps with more yet
// to come.
bool same_models(const DemoState& now, const DemoState& next) {
  const size_t n = std::min(now.models.size(), next.models.size());
  return now.map == next.map &&
         std::equal(now.models.begin(), now.models.begin() + static_cast<std::ptrdiff_t>(n),
                    next.models.begin());
}

// Every view's level on `map` for the `nth` time placed on one clock, as level `level`.
void place_level(Together& m, std::span<const std::vector<rp::ViewTimeline>> marks,
                 const std::string& map, int nth) {
  std::vector<TogetherLevel*> of;
  std::vector<rp::ViewTimeline> lines;
  for (size_t v = 0; v < m.views.size(); v++) {
    int seen = 0;
    for (size_t l = 0; l < m.views[v].levels.size(); l++) {
      TogetherLevel& level = m.views[v].levels[l];
      if (level.map != map || seen++ != nth) continue;
      of.push_back(&level);
      lines.push_back(marks[v][l]);
    }
  }
  std::vector<rp::ViewSync> syncs;
  if (of.empty() || !rp::sync_views(lines, {}, syncs)) return;
  int64_t from = 0, to = 0;
  bool any = false;
  const int level = static_cast<int>(m.levels.size());
  for (size_t i = 0; i < of.size(); i++) {
    of[i]->sync = syncs[i];
    if (of.size() == 1) of[i]->sync.placed = true;  // alone on its level: its clock is the level's
    if (!of[i]->sync.placed) continue;
    of[i]->level = level;
    const int64_t a = rp::to_timeline(of[i]->sync, of[i]->start_ms);
    const int64_t b = rp::to_timeline(of[i]->sync, of[i]->end_ms);
    from = any ? std::min(from, a) : a;
    to = any ? std::max(to, b) : b;
    any = true;
  }
  if (!any) return;
  const double begins = m.levels.empty() ? 0 : m.levels.back().from_s + m.levels.back().length_s;
  m.levels.push_back({map, begins, seconds(to - from), from});
}

}  // namespace

bool same_name(std::string_view a, std::string_view b) {
  const auto fold = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
  return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                    [&](char x, char y) { return fold(x) == fold(y); });
}

rp::ViewTimeline view_timeline(const ViewMarks& marks) {
  rp::ViewTimeline out;
  out.player = marks.player;
  out.start_ms = marks.start_ms;
  out.end_ms = marks.end_ms;
  for (const TimelineClock& c : marks.clock) out.clock.push_back({c.local_ms, c.server_ms});
  for (const TimelineEvent& e : marks.events) out.events.push_back({e.local_ms, e.key});
  for (const TimelinePath& p : marks.paths) {
    rp::SyncPath& path = out.paths.emplace_back();
    path.player = p.player;
    path.step = marks.step;
    path.points.reserve(p.points.size());
    for (const TimelinePoint& at : p.points) path.points.push_back({at.local_ms, at.x, at.y, at.z});
  }
  return out;
}

bool join_demos(std::vector<TogetherFile> files, const ClientModule* module,
                const std::atomic<bool>& stop, Together& out, std::string& error) {
  out = {};
  // The files read a few at a time, each on its own.
  std::vector<ReadFile> read(files.size());
  std::atomic<size_t> taken{0};
  const auto work = [&] {
    for (size_t i = taken++; i < files.size() && !stop; i = taken++)
      read_file(std::move(files[i]), module, stop, read[i]);
  };
  {
    Helpers beside;
    for (size_t i = 1; i < std::min(kReadAtOnce, files.size()); i++)
      beside.threads.emplace_back(work);
    work();
  }
  if (stop) return false;
  std::vector<std::vector<rp::ViewTimeline>> marks;
  for (size_t i = 0; i < read.size(); i++) {
    if (!read[i].ok) {
      if (i == 0) {  // the one that plays: nothing to join the others to
        error = read[i].view.name + ": " + read[i].why;
        return false;
      }
      out.notes.push_back(read[i].view.name + " is left out: " + read[i].why);
      continue;
    }
    marks.push_back(std::move(read[i].marks));
    out.views.push_back(std::move(read[i].view));
  }
  // The match's levels in the order the recordings run through them, the picked one's first.
  std::vector<std::pair<std::string, int>> order;
  for (const TogetherView& v : out.views) {
    // One that shares no level with those before it follows them.
    size_t after = order.size();
    for (size_t i = order.size(); i-- > 0;)
      for (const TogetherLevel& l : v.levels)
        if (order[i].first == l.map) after = i;
    for (size_t l = 0; l < v.levels.size(); l++) {
      const auto nth = static_cast<int>(
          std::count_if(v.levels.begin(), v.levels.begin() + static_cast<std::ptrdiff_t>(l),
                        [&](const TogetherLevel& e) { return e.map == v.levels[l].map; }));
      const std::pair<std::string, int> key{v.levels[l].map, nth};
      const auto it = std::find(order.begin(), order.end(), key);
      if (it != order.end()) {
        after = static_cast<size_t>(it - order.begin()) + 1;
      } else {
        order.insert(order.begin() + static_cast<std::ptrdiff_t>(after), key);
        after++;
      }
    }
  }
  for (const auto& [map, nth] : order) place_level(out, marks, map, nth);
  // A view on none of the levels is no part of the match.
  for (size_t i = out.views.size(); i-- > 0;) {
    const auto& levels = out.views[i].levels;
    const bool placed = std::any_of(levels.begin(), levels.end(),
                                    [](const TogetherLevel& l) { return l.level >= 0; });
    if (placed) continue;
    out.notes.push_back(out.views[i].name +
                        " is left out: nothing in it shows when in the match it was recorded");
    if (i == 0) {
      error = out.notes.back();
      return false;
    }
    out.views.erase(out.views.begin() + static_cast<std::ptrdiff_t>(i));
  }
  if (out.views.size() < 2) {
    error = out.notes.empty() ? "there is no other demo to join it with" : out.notes.front();
    return false;
  }
  if (!out.levels.empty()) out.length_s = out.levels.back().from_s + out.levels.back().length_s;
  return true;
}

double match_at(const Together& m, int view, double line_s) {
  if (view < 0 || static_cast<size_t>(view) >= m.views.size()) return line_s;
  const TogetherLevel* l = level_at_line(m.views[static_cast<size_t>(view)], line_s);
  if (l == nullptr || l->level < 0) return line_s;
  TogetherCorner from = l->corners.front();
  for (const TogetherCorner& c : l->corners)
    if (c.line_s <= line_s) from = c;
  const double local = from.local_s + (line_s - from.line_s);
  const TogetherSpan& at = m.levels[static_cast<size_t>(l->level)];
  const auto ms = static_cast<int64_t>(std::llround(local * 1000));
  return at.from_s + seconds(rp::to_timeline(l->sync, ms) - at.origin_ms);
}

double line_at(const Together& m, int view, double match_s) {
  const TogetherLevel* l = running(m, view, match_s);
  if (l == nullptr) return -1;
  // The place on the common clock back on the view's own, whole milliseconds and what is over.
  const TogetherSpan& at = m.levels[static_cast<size_t>(l->level)];
  const double common = (match_s - at.from_s) * 1000 + static_cast<double>(at.origin_ms);
  const double whole = std::floor(common);
  const double local =
      (static_cast<double>(rp::to_local(l->sync, static_cast<int64_t>(whole))) + common - whole) /
      1000;
  TogetherCorner from = l->corners.front();
  double most = -1;  // the timeline may not pass the next corner: a stall it leaves out
  for (const TogetherCorner& c : l->corners) {
    if (c.local_s <= local) {
      from = c;
      most = -1;
    } else if (most < 0) {
      most = c.line_s;
    }
  }
  const double line = std::max(from.line_s, from.line_s + (local - from.local_s));
  return most >= 0 ? std::min(line, most) : line;
}

std::string player_at(const Together& m, int view, double match_s) {
  const TogetherLevel* l = running(m, view, match_s);
  return l == nullptr ? std::string() : l->player;
}

int next_view(const Together& m, int on, double match_s) {
  const int n = static_cast<int>(m.views.size());
  for (int i = 1; i <= n; i++) {
    const int v = (std::max(on, 0) + i) % n;
    if (v != on && has_left(m, v, match_s)) return v;
  }
  return -1;
}

int view_of(const Together& m, std::string_view player, double match_s) {
  for (size_t v = 0; v < m.views.size(); v++) {
    const TogetherLevel* l = running(m, static_cast<int>(v), match_s);
    if (l != nullptr && !player.empty() && same_name(l->player, player)) return static_cast<int>(v);
  }
  return -1;
}

int view_for(const Together& m, int on, double& match_s) {
  if (running(m, on, match_s) != nullptr) return on;
  if (const int v = next_view(m, on, match_s); v >= 0) return v;
  int soonest = -1;
  double from = 0;
  for (size_t v = 0; v < m.views.size(); v++)
    for (const TogetherLevel& l : m.views[v].levels) {
      if (l.level < 0 || l.corners.empty()) continue;
      const double begins = span_of(m, l).first;
      if (begins < match_s || (soonest >= 0 && begins >= from)) continue;
      soonest = static_cast<int>(v);
      from = begins;
    }
  if (soonest >= 0) match_s = from;
  return soonest;
}

TimedemoStep take_view(Together& m, int on, int to, double match_s, Timedemo& t, DemoScan& scan,
                       std::string& error) {
  const double line = line_at(m, to, match_s);
  if (on == to || line < 0) {
    error = "that player's demo does not cover this moment";
    return TimedemoStep::error;
  }
  TogetherView& next = m.views[static_cast<size_t>(to)];
  // How the match is watched goes over; where it stands is the view's own.
  next.run.paced = t.paced;
  next.run.hear = t.hear;
  next.run.seek_prints = t.seek_prints;
  next.run.quit_after = t.quit_after;
  next.run.smooth = t.smooth;
  next.run.lerp.curve = t.lerp.curve;
  next.run.lerp.even = t.lerp.even;
  next.run.lerp.strides = t.lerp.strides;
  // A demo ends when its last frame is read: stood a moment short of it.
  const TimedemoStep step = demo_seek(next.run, line, error);
  if (step == TimedemoStep::error) return step;
  const bool same = same_models(t.demo.state, next.run.demo.state);
  TogetherView& last = m.views[static_cast<size_t>(on)];
  last.run = std::move(t);
  last.scan = std::move(scan);
  t = std::move(next.run);
  scan = std::move(next.scan);
  next.run = {};
  next.scan = {};
  return same ? TimedemoStep::frame : TimedemoStep::new_level;
}

}  // namespace shooters_edge::client
