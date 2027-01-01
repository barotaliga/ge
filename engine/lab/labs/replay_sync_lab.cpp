// LAB `replay-sync`: how well the replay sync (engine/replay/sync.hpp) places several players'
// recordings of one match on one timeline, against a made match whose truth is known
// (replay/sync_trial.hpp). Five recordings, one of each kind of evidence: one with the server's
// clock, one placed by shared events alone, one refined by players seen in two views, one whose
// clock runs fast, one begun late. A line a view: its true offset, the offset found, the error,
// what placed it, and how much of the match an eye may switch into. The picture is each view's
// confidence along the match.
//
// ge:summary Lab: replay sync's offsets, drift and confidence against a made match's truth
// ge:keywords lab replay-sync replay-merge sync offset drift confidence span truth made-match
// ge:skill labs replay
// ge:test tests/lab_runner_test.cpp
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "replay/sync.hpp"
#include "replay/sync_trial.hpp"

namespace {

namespace gr = ge::replay;
namespace gl = ge::lab;

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

const char* word(gr::SyncMethod m) {
  switch (m) {
    case gr::SyncMethod::clock:
      return "clock";
    case gr::SyncMethod::events:
      return "events";
    case gr::SyncMethod::paths:
      return "paths";
    case gr::SyncMethod::none:
      break;
  }
  return "none";
}

struct Case {
  const char* name;
  gr::trial::Recording recording;
  int64_t bound_ms;  // how far from the truth its offset may land
};

void run(gl::Lab& lab) {
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  const auto jitter = static_cast<int64_t>(lab.arg_num("jitter"));
  const double fast = lab.arg_num("fast");
  const float floor = static_cast<float>(lab.arg_num("floor"));
  const gr::trial::Truth truth = gr::trial::match(false, seed);

  std::vector<Case> cases;
  {
    gr::trial::Recording r;
    r.player = 0;
    r.start_ms = 4000;
    r.clock = true;
    cases.push_back({"clock", r, 0});
    r = {};
    r.player = 1;
    r.start_ms = 12345;
    r.jitter_ms = jitter;
    r.paths = false;
    cases.push_back({"events", r, jitter});
    r.player = 2;
    r.start_ms = 30000;
    r.paths = true;
    cases.push_back({"paths", r, 3});
    r.player = 3;
    r.start_ms = 5000;
    r.fast_ppm = fast;
    cases.push_back({"fast-clock", r, 8});
    r = {};
    r.player = 1;
    r.start_ms = 200000;
    r.jitter_ms = jitter;
    cases.push_back({"late", r, 3});
    r = {};
    r.player = 2;
    r.start_ms = 12000;
    r.jitter_ms = jitter;
    r.fast_ppm = -20000;
    r.uneven = 0.04;
    cases.push_back({"uneven-clock", r, 600});
  }
  std::vector<gr::ViewTimeline> views;
  views.reserve(cases.size());
  for (const Case& c : cases) views.push_back(gr::trial::view(truth, c.recording));
  std::vector<gr::ViewSync> sync;
  gr::sync_views(views, {}, sync);

  gl::LabTable t{"six recordings of one ten-minute match, placed on the server's clock",
                 {"view", "true-ms", "found-ms", "worst-ms", "drift-ppm", "by", "evidence",
                  "confirmed-s", "of-s"},
                 {}};
  const gl::ChartFrame frame{"SYNC CONFIDENCE ALONG THE MATCH",
                             "seed " + lab.arg("seed") + ", events up to " + lab.arg("jitter") +
                                 " ms late, one clock " + lab.arg("fast") + " ppm fast",
                             "match time (s)", ""};
  std::vector<std::string> names;
  std::vector<double> cells;  // a row a view, a column a second
  for (size_t i = 0; i < cases.size(); i++) {
    const Case& c = cases[i];
    const gr::ViewSync& s = sync[i];
    // The worst miss over the view's length: where its moments land against where they were.
    int64_t worst = 0;
    for (int64_t server = c.recording.start_ms; server <= gr::trial::kMatchMs; server += 10000)
      worst = std::max(
          worst, gr::trial::off(gr::to_timeline(s, gr::trial::local(c.recording, server)), server));
    int64_t sure = 0;
    names.emplace_back(c.name);
    for (int64_t ms = 0; ms < gr::trial::kMatchMs; ms += 1000) {
      const float conf = gr::confidence_at(s, ms + 500);
      if (conf >= floor) sure += 1000;
      cells.push_back(static_cast<double>(conf));
    }
    const int64_t length = gr::trial::kMatchMs - c.recording.start_ms;
    const std::string key = std::string("view-") + c.name;
    lab.metric(key + ".offset-error", static_cast<double>(worst), "ms");
    lab.metric(key + ".drift", s.drift_ppm, "ppm");
    lab.metric(key + ".confirmed", static_cast<double>(sure) / 1000, "s");
    t.rows.push_back({c.name, std::to_string(c.recording.start_ms),
                      s.placed ? std::to_string(s.offset_ms) : "-", std::to_string(worst),
                      fmt(s.drift_ppm, 1), word(s.method), std::to_string(s.evidence),
                      std::to_string(sure / 1000), std::to_string(length / 1000)});
    if (!s.placed)
      lab.fail(std::string("the view '") + c.name + "' was not placed: " + s.note,
               "next: run tests/replay_sync_test.cpp; skill: replay.");
    else if (worst > c.bound_ms)
      lab.fail(std::string("the view '") + c.name + "' lands " + std::to_string(worst) +
                   " ms from the truth; its bound is " + std::to_string(c.bound_ms) + " ms",
               "next: run tests/replay_sync_test.cpp and read docs/replays.md § Merging views; "
               "skill: replay.");
  }
  lab.table(std::move(t));
  lab.shot(
      {"confidence",
       frame.title,
       "Each recording's confidence second by second on the match's timeline, darker is surer: "
       "full where the server's clock is carried, lighter where shared events confirm five "
       "seconds each side, dark again where another player was in sight and the paths fitted.",
       "the clock row dark throughout; the events row lighter with short gaps; the paths "
       "rows mostly dark; the late row empty until 200 s; the uneven row dark but for the turns",
       {{"seed", lab.arg("seed")}, {"jitter", lab.arg("jitter")}, {"fast", lab.arg("fast")}}},
      gl::to_picture(gl::heatmap_chart(frame, names, cells, 0, 600).plot));
  lab.note(
      "worst-ms is the farthest any moment of the view lands from where it happened, over "
      "the whole match; confirmed-s counts the match time where the view's confidence is at "
      "least the floor, the stretches an eye may switch into.");
}

const gl::LabSpec kSpec{
    "replay-sync",
    gl::LabKind::sim,
    "engine",
    "engine/replay/sync.hpp",
    "replay",
    "How near the truth does the sync place each kind of recording, and how much of the match "
    "is confirmed?",
    {
        {"seed", "38", "the made match's stream"},
        {"jitter", "60", "how late an event may show in a view, ms"},
        {"fast", "200", "how fast the fast-clock view's clock runs, parts in a million"},
        {"floor", "0.5", "the confidence an eye switches at"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
