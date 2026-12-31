// A joined match's part of the playback (together_play.hpp).
//
// ge:summary A joined match watched: the join on its thread, views switched, the match's clock
// ge:keywords together-play demo_view jump next-player switch-view joined-match background-join
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_together_test.cpp
#include "shooters_edge/client/demos/together_play.hpp"

#include <algorithm>
#include <atomic>
#include <string_view>
#include <thread>
#include <utility>

#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"

namespace shooters_edge::client {

struct TogetherJob {
  std::atomic<bool> stop{false}, done{false};
  bool ok = false;
  Together match;
  std::string error;
  std::thread thread;

  TogetherJob() = default;
  TogetherJob(const TogetherJob&) = delete;
  TogetherJob& operator=(const TogetherJob&) = delete;
  ~TogetherJob() {
    stop = true;
    if (thread.joinable()) thread.join();
  }
};

namespace {

// What the playback keeps of the last view's recording let go: found again for the new one.
void another_recording(DemoPlayback& p) {
  p.highlights = {};
  p.markers.clear();
  p.marked_for = -2;
  p.plan = {};
  p.plan_state = 0;
  p.matches.reset();
  p.watched = nullptr;
  p.keys_state = 0;
  p.keys_read = nullptr;
  replays_reset(p.replays);
  p.jumps++;
}

std::string name_at(const Together& m, int view, double at_s) {
  std::string name = player_at(m, view, at_s);
  return name.empty() ? m.views[static_cast<size_t>(view)].name : name;
}

// The view `to` taken up at `at_s` on the match's clock.
TimedemoStep go(DemoPlayback& p, Timedemo& t, int to, double at_s, std::vector<std::string>& say,
                std::string& error) {
  TogetherPlay& g = p.together;
  std::string why;
  const TimedemoStep step = take_view(*g.match, g.on, to, at_s, t, p.scan, why);
  if (step == TimedemoStep::error) {
    say.push_back("That player's demo does not play on: " + why);
    error.clear();
    return TimedemoStep::frame;
  }
  g.on = to;
  another_recording(p);
  p.match_starts = t.demo.state.match_starts;
  say.push_back("Watching " + name_at(*g.match, to, at_s) + ".");
  return step;
}

// The joined match taken in: the demo playing is its first view.
void take_in(TogetherPlay& g, Timedemo& t, std::vector<std::string>& say) {
  const std::shared_ptr<TogetherJob> job = std::exchange(g.job, nullptr);
  for (const std::string& note : job->match.notes) say.push_back("demo: " + note + ".");
  if (!job->ok) {
    if (job->match.notes.empty()) say.push_back("demo: not joined: " + job->error + ".");
    return;
  }
  g.match = std::make_unique<Together>(std::move(job->match));
  g.on = 0;
  TogetherView& first = g.match->views.front();  // the one playing stands for it
  first.run = {};
  first.scan = {};
  // A series' next recording is another view, which the match goes to by itself.
  t.demo.series.reset();
  t.start.series.reset();
  for (DemoSnap& s : t.snaps) s.demo.series.reset();
  std::string who;
  for (const TogetherView& v : g.match->views) {
    std::string name;
    for (const TogetherLevel& l : v.levels)
      if (name.empty()) name = l.player;
    who += (who.empty() ? "" : ", ") + (name.empty() ? v.name : name);
  }
  say.push_back(std::to_string(g.match->views.size()) +
                " players' demos of this match play as one: " + who +
                ". Jump goes to the next player.");
}

// The player picked by name, once the recording has him.
void look_for_wanted(TogetherPlay& g, Timedemo& t) {
  if (g.wanted.empty()) return;
  if (t.demo.track >= 0) {  // the viewer chose another meanwhile
    g.wanted.clear();
    return;
  }
  for (int slot = 0; slot < static_cast<int>(t.demo.state.names.size()); slot++) {
    const std::string& name = t.demo.state.names[static_cast<size_t>(slot)];
    if (name.empty() || !same_name(shown_name(name), shown_name(g.wanted))) continue;
    t.demo.track = slot;
    g.wanted.clear();
    return;
  }
}

}  // namespace

std::vector<std::string> files_to_join(const std::vector<ge::replay::RecordingFacts>& copies) {
  std::vector<std::string> out;
  if (copies.empty() || copies.front().recorder.empty()) return out;
  std::vector<std::string_view> whose{copies.front().recorder};
  for (const ge::replay::RecordingFacts& f : copies) {
    if (f.recorder.empty() || std::ranges::find(whose, f.recorder) != whose.end()) continue;
    whose.push_back(f.recorder);
    out.push_back(f.path);
  }
  return out;
}

void together_reset(TogetherPlay& g) {
  const bool held = g.jump_held;
  g = {};
  g.jump_held = held;
}

void together_begin(TogetherPlay& g, const Timedemo& t, std::vector<TogetherFile> others) {
  together_reset(g);
  std::vector<TogetherFile> files;
  if (const DemoSeries* s = t.start.series.get(); s != nullptr && s->views()) {
    for (size_t i = 0; i < s->entries.size(); i++) files.push_back({s->names[i], s->entries[i]});
  } else {
    if (others.empty()) return;
    files.push_back({t.name, t.start.bytes});
  }
  for (TogetherFile& f : others) files.push_back(std::move(f));
  g.job = std::make_shared<TogetherJob>();
  TogetherJob* const job = g.job.get();  // it waits for its thread before it goes
  job->thread = std::thread([job, files = std::move(files), module = t.start.state.module] {
    job->ok = join_demos(files, module, job->stop, job->match, job->error);
    job->done = true;
  });
}

bool together_on(const TogetherPlay& g) { return g.match != nullptr || g.job != nullptr; }

double playback_now(const DemoPlayback& p, const Timedemo& t) {
  const TogetherPlay& g = p.together;
  return g.match != nullptr ? match_at(*g.match, g.on, t.timeline.t) : t.timeline.t;
}

double playback_length(const DemoPlayback& p, const Timedemo& t) {
  if (p.together.match != nullptr) return p.together.match->length_s;
  return std::max(p.scan.length_s, t.timeline.t);
}

double playback_shift(const DemoPlayback& p, const Timedemo& t) {
  return playback_now(p, t) - t.timeline.t;
}

WatchedPlace picked_place(const DemoPlayback& p, const Timedemo& t) {
  const TogetherPlay& g = p.together;
  if (g.match == nullptr || g.on == 0) return {t.timeline.t, p.scan.length_s};
  const double length = g.match->views.front().scan.length_s;
  const double line = line_at(*g.match, 0, playback_now(p, t));
  return {line >= 0 ? line : length, length};
}

std::optional<TimedemoStep> together_step(DemoPlayback& p, Timedemo& t,
                                          std::vector<std::string>& say, std::string& error) {
  TogetherPlay& g = p.together;
  if (g.job != nullptr && g.job->done) take_in(g, t, say);
  int next = std::exchange(g.next_ask, 0);
  const std::string player = std::exchange(g.player_ask, {});
  if (g.match == nullptr) {
    look_for_wanted(g, t);
    if (g.job != nullptr && (next > 0 || !player.empty()))
      say.push_back("The other players' demos are still being read.");
    return std::nullopt;
  }
  const Together& m = *g.match;
  double now = playback_now(p, t);
  int to = g.on;
  if (!player.empty()) {
    to = view_of(m, player, now);
    if (to < 0) {
      say.push_back("There is no demo of " + player + " at this moment.");
      to = g.on;
    }
  }
  for (; next > 0; next--) {
    const int after = next_view(m, to, now);
    if (after < 0) {
      say.push_back("No other player's demo covers this moment.");
      break;
    }
    to = after;
  }
  // A seek on the match's clock (a skip is one, from here), in a view that covers it.
  double seek = std::exchange(p.seek_ask, -1);
  if (p.share_ask >= 0) seek = std::clamp(std::exchange(p.share_ask, -1), 0.0, 1.0) * m.length_s;
  if (p.share_skip_ask != 0) p.skip_ask += std::exchange(p.share_skip_ask, 0) * m.length_s;
  if (p.skip_ask != 0)
    seek = std::max(0.0, (seek >= 0 ? seek : now) + std::exchange(p.skip_ask, 0));
  if (seek >= 0) {
    now = std::clamp(seek, 0.0, std::max(0.0, m.length_s - 0.5));
    const int covers = view_for(m, to, now);
    if (covers >= 0) to = covers;
    if (to == g.on) p.seek_ask = std::max(0.0, line_at(m, to, now));
  }
  if (to == g.on) return std::nullopt;
  return go(p, t, to, now, say, error);
}

std::optional<TimedemoStep> together_carry_on(DemoPlayback& p, Timedemo& t,
                                              std::vector<std::string>& say, std::string& error) {
  const TogetherPlay& g = p.together;
  if (g.match == nullptr) return std::nullopt;
  double now = playback_now(p, t) + 0.02;
  int to = next_view(*g.match, g.on, now);
  if (to < 0) {  // over for all of them: the match's next level, or a gap none recorded
    now += kTogetherLeastS;
    to = view_for(*g.match, g.on, now);
  }
  if (to < 0 || to == g.on) return std::nullopt;
  return go(p, t, to, now, say, error);
}

std::vector<std::string> together_lines(const DemoPlayback& p, const Timedemo& t) {
  const TogetherPlay& g = p.together;
  if (g.match == nullptr)
    return {g.job != nullptr ? "The other players' demos are still being read."
                             : "This demo plays alone: no other player's demo is joined to it "
                               "(playdemo <demo> <demo> ...)."};
  const double now = playback_now(p, t);
  std::vector<std::string> out;
  for (size_t v = 0; v < g.match->views.size(); v++) {
    const int view = static_cast<int>(v);
    std::string name;
    for (const TogetherLevel& l : g.match->views[v].levels)
      if (name.empty()) name = l.player;
    out.push_back((name.empty() ? g.match->views[v].name : name) +
                  (view == g.on                        ? "  (watched)"
                   : line_at(*g.match, view, now) >= 0 ? ""
                                                       : "  (no demo of this moment)"));
  }
  return out;
}

}  // namespace shooters_edge::client
