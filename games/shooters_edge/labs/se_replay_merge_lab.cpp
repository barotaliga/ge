// LAB `se-replay-merge`: A MATCH FILE CUT INTO ITS PLAYERS' RECORDINGS AND PUT TOGETHER AGAIN. A
// team match of bots on the fixture halls (bot/q1/match.hpp) is recorded as every view at once
// and packed as a replay file. The engine's export (engine/replay/export.hpp) over the game's
// writers (cli/demo_formats.hpp) cuts it into one recording a player; the engine's merge
// (engine/replay/merge.hpp) over the game's readers then places every one of those recordings on
// one timeline and writes them as one series. The lab holds both ends: a file a player, each
// opening as a client recording, and every view placed at the same offset as the others, since
// they are views of one match.
//
// The counts, the offsets and the evidence behind them are deterministic; the bytes and the
// seconds are measured.
//
// ge:summary Lab: a bot match's file exported as each player's recording and merged back
// ge:keywords lab se-replay-merge replay-export replay-merge demo-export demo-merge sync offset
// ge:keywords view-reader demo-format series timeline
// ge:skill shooter replay labs
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "bot/q1/match.hpp"
#include "bot/runs/pilot_run.hpp"
#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "replay/export.hpp"
#include "replay/merge.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_together.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace rp = ge::replay;
using ge::core::num::to_fixed;

double seconds_since(std::chrono::steady_clock::time_point t0) {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

const char* method_word(rp::SyncMethod m) {
  switch (m) {
    case rp::SyncMethod::clock:
      return "the server's clock";
    case rp::SyncMethod::events:
      return "shared events";
    case rp::SyncMethod::paths:
      return "players' paths";
    case rp::SyncMethod::none:
      break;
  }
  return "nothing";
}

// `inputs` with the first one shortened to its middle half, merged with only the common part kept:
// every view must come out no longer than that half, a frame or two aside.
void run_trimmed(gl::Lab& lab, std::vector<rp::MergeInput> inputs) {
  const std::vector<rp::ViewReader> readers = shooters_edge::cli::se_view_readers();
  std::string error;
  std::vector<rp::ReadView> read;
  std::vector<uint8_t> half, recording, series;
  rp::TrimCut cut;
  rp::MergedViews merged;
  const auto shorten = [&] {
    if (!readers[0].read(inputs[0].bytes, read, error)) return false;
    const int64_t end = read[0].timeline.end_ms;
    return readers[0].cut(read[0].ged, end / 4, end * 3 / 4, half, cut, error) &&
           cl::unpack_demo(half, recording, error);
  };
  if (!shorten()) {
    lab.fail("se-replay-merge: a recording was not shortened: " + error,
             "next: run tests/shooters_edge_demo_trim_test.cpp");
    return;
  }
  inputs[0].bytes = recording;
  if (!rp::merge_views(inputs, readers, {}, "the common part", series, merged, error, true)) {
    lab.fail("se-replay-merge: the trimmed merge: " + error,
             "next: run tests/shooters_edge_demo_trim_test.cpp");
    return;
  }
  gl::LabTable table{"Merged with only the common part kept (the first view is half as long)",
                     {"View", "Cut from its start, s", "Cut from its end, s"},
                     {}};
  int64_t least = INT64_MAX, most = 0;  // cut from a view that was whole
  for (size_t i = 0; i < merged.cuts.size(); i++) {
    const rp::ViewCut& c = merged.cuts[i];
    table.rows.push_back({merged.views[i].name, to_fixed(static_cast<double>(c.start_ms) / 1000, 2),
                          to_fixed(static_cast<double>(c.end_ms) / 1000, 2)});
    if (i == 0) continue;
    least = std::min({least, c.start_ms, c.end_ms});
    most = std::max({most, c.start_ms, c.end_ms});
  }
  lab.table(table);
  lab.metric("trim.views", static_cast<double>(merged.cuts.size()), "views");
  lab.metric("trim.least-ms", static_cast<double>(least), "ms");
  lab.metric("trim.most-ms", static_cast<double>(most), "ms");
  const int64_t quarter = cut.from_ms;
  if (merged.cuts.size() != inputs.size() || std::abs(least - quarter) > 200 ||
      std::abs(most - quarter) > 200)
    lab.fail("se-replay-merge: a quarter of the match (" + std::to_string(quarter) +
                 " ms) was to go from each end of the whole views, and " + std::to_string(least) +
                 " to " + std::to_string(most) + " ms did",
             "next: read client/demos/demo_trim.cpp, then engine/replay/trim.hpp");
}

// The recordings joined as the window plays them (client/demos/demo_together.hpp): at each tenth of
// the match every view that covers it is taken up, and must stand at that moment.
void run_joined(gl::Lab& lab, const std::vector<rp::MergeInput>& inputs) {
  std::vector<cl::TogetherFile> files;
  files.reserve(inputs.size());
  for (const rp::MergeInput& in : inputs)
    files.push_back({in.name, {in.bytes.begin(), in.bytes.end()}});
  const std::atomic<bool> stop{false};
  cl::Together match;
  std::string error;
  const auto t_join = std::chrono::steady_clock::now();
  if (!cl::join_demos(files, nullptr, stop, match, error)) {
    lab.fail("se-replay-merge: the recordings do not play as one: " + error,
             "next: run tests/shooters_edge_demo_together_test.cpp");
    return;
  }
  const double join_s = seconds_since(t_join);
  cl::Timedemo t = std::move(match.views[0].run);
  cl::DemoScan scan = std::move(match.views[0].scan);
  int on = 0, switches = 0;
  double worst = 0, spent = 0;
  for (int tenth = 1; tenth < 10; tenth++) {
    const double at = match.length_s * tenth / 10;
    for (size_t k = 0; k < match.views.size(); k++) {
      const int to = cl::next_view(match, on, at);
      if (to < 0) break;
      const auto t_switch = std::chrono::steady_clock::now();
      if (cl::take_view(match, on, to, at, t, scan, error) == cl::TimedemoStep::error) {
        lab.fail("se-replay-merge: a view was not taken up: " + error,
                 "next: read client/demos/demo_together.cpp's take_view");
        return;
      }
      spent += seconds_since(t_switch);
      on = to;
      switches++;
      worst = std::max(worst, std::abs(cl::match_at(match, on, t.timeline.t) - at));
    }
  }
  lab.metric("joined.views", static_cast<double>(match.views.size()), "views");
  lab.metric("joined.switches", switches, "switches");
  lab.metric("joined.worst-ms", std::round(worst * 1000), "ms");
  lab.metric("joined.seconds", join_s, "s", gl::Det::measured);
  lab.metric("joined.switch-ms", switches > 0 ? spent * 1000 / switches : 0, "ms",
             gl::Det::measured);
  if (match.views.size() != inputs.size() || switches == 0 || worst > 0.1)
    lab.fail("se-replay-merge: " + std::to_string(match.views.size()) + " of " +
                 std::to_string(inputs.size()) + " recordings play as one, " +
                 std::to_string(switches) + " switches, the worst " + to_fixed(worst * 1000, 0) +
                 " ms off the moment",
             "next: read client/demos/demo_together.cpp");
}

void run(gl::Lab& lab) {
  const double minutes = lab.arg_num("minutes");
  std::string error;
  std::vector<uint8_t> halls;
  if (!ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &halls, &error)) {
    lab.fail("se-replay-merge: the fixture halls: " + error, "next: run tests/bsp_write_test.cpp");
    return;
  }
  ge::quakec::Progs progs;
  if (!cl::baseline_progs(progs, error)) {
    lab.fail("se-replay-merge: the baseline mod: " + error,
             "next: run tests/shooters_edge_baseline_mod_test.cpp");
    return;
  }
  cn::TeamMatchOptions o;
  o.map = halls;
  o.map_name = "halls";
  o.entities = cn::kTeamHallsEntities;
  o.progs = &progs;
  o.frames = static_cast<int>(std::lround(minutes * 60 * 1000 / shooters_edge::bots::kPilotMsec));
  const cn::TeamMatchReport match = cn::run_team_match(o);
  if (!match.ok) {
    lab.fail("se-replay-merge: the match: " + match.error,
             "next: run tests/shooters_edge_team_test.cpp");
    return;
  }
  std::vector<uint8_t> file;
  if (!cl::pack_demo(match.mvd, file, error)) {
    lab.fail("se-replay-merge: the match's recording does not pack: " + error,
             "next: run tests/shooters_edge_demo_v2_test.cpp");
    return;
  }

  // The export: a recording a player.
  const auto t_export = std::chrono::steady_clock::now();
  rp::ExportResult made;
  if (!rp::export_demos(file, {}, shooters_edge::cli::se_demo_formats(), made, error)) {
    lab.fail("se-replay-merge: the export: " + error,
             "next: run tests/shooters_edge_demo_formats_test.cpp");
    return;
  }
  const double export_s = seconds_since(t_export);
  gl::LabTable files{"The match file exported: a recording a player",
                     {"File", "Player", "Bytes", "Opens as", "Frames"},
                     {}};
  int opened = 0;
  size_t exported_bytes = 0;
  for (const rp::ExportFile& f : made.files) {
    exported_bytes += f.bytes.size();
    cl::Demo d;
    std::string why;
    std::string kind = "refused";
    int64_t frames = -1;
    if (cl::open_demo(f.bytes, d, why)) {
      kind = d.state.format == cl::DemoFormat::client ? "a client recording" : "another format";
      while (cl::next_frame(d, why) == cl::DemoRead::frame) {
      }
      frames = d.state.frames;
      if (d.state.format == cl::DemoFormat::client && frames > 0) opened++;
    }
    files.rows.push_back(
        {f.name, f.player.name, std::to_string(f.bytes.size()), kind, std::to_string(frames)});
  }
  lab.table(files, gl::Det::measured);
  lab.metric("export.files", static_cast<double>(made.files.size()), "files");
  lab.metric("export.levels", made.levels, "levels");
  lab.metric("export.opened", opened, "files");
  lab.metric("export.match-bytes", static_cast<double>(file.size()), "bytes", gl::Det::measured);
  lab.metric("export.bytes", static_cast<double>(exported_bytes), "bytes", gl::Det::measured);
  lab.metric("export.seconds", export_s, "s", gl::Det::measured);
  if (made.files.size() < 2 || opened != static_cast<int>(made.files.size())) {
    lab.fail("se-replay-merge: " + std::to_string(opened) + " of " +
                 std::to_string(made.files.size()) + " exported recordings open and play",
             "next: run tests/shooters_edge_demo_formats_test.cpp");
    return;
  }

  // The merge: every one of them back on one timeline.
  std::vector<rp::MergeInput> inputs;
  inputs.reserve(made.files.size());
  for (const rp::ExportFile& f : made.files) inputs.push_back({f.name, f.bytes});
  const auto t_merge = std::chrono::steady_clock::now();
  std::vector<uint8_t> series;
  rp::MergedViews merged;
  if (!rp::merge_views(inputs, shooters_edge::cli::se_view_readers(), {}, "the lab's match", series,
                       merged, error)) {
    lab.fail("se-replay-merge: the merge: " + error,
             "next: run tests/shooters_edge_demo_formats_test.cpp");
    return;
  }
  const double merge_s = seconds_since(t_merge);
  gl::LabTable views{
      "The recordings merged: each view's place on the match's timeline",
      {"View", "Player", "Placed", "Offset ms", "Within ms", "By", "Evidence", "Confirmed s"},
      {}};
  int placed = 0;
  int64_t low = 0, high = 0, worst = 0;
  for (const rp::ViewEntry& v : merged.views) {
    int64_t confirmed = 0;
    for (const rp::SyncSpan& s : v.sync.spans) confirmed += s.to_ms - s.from_ms;
    if (v.sync.placed) {
      low = placed == 0 ? v.sync.offset_ms : std::min(low, v.sync.offset_ms);
      high = placed == 0 ? v.sync.offset_ms : std::max(high, v.sync.offset_ms);
      worst = std::max(worst, v.sync.error_ms);
      placed++;
    }
    views.rows.push_back({v.name, std::to_string(v.player), v.sync.placed ? "yes" : "no",
                          std::to_string(v.sync.offset_ms), std::to_string(v.sync.error_ms),
                          method_word(v.sync.method), std::to_string(v.sync.evidence),
                          to_fixed(static_cast<double>(confirmed) / 1000.0, 1)});
  }
  lab.table(views);
  lab.metric("merge.views", static_cast<double>(merged.views.size()), "views");
  lab.metric("merge.levels", static_cast<double>(merged.levels.size()), "levels");
  lab.metric("merge.placed", placed, "views");
  lab.metric("merge.offset-spread-ms", static_cast<double>(high - low), "ms");
  lab.metric("merge.worst-error-ms", static_cast<double>(worst), "ms");
  lab.metric("merge.series-bytes", static_cast<double>(series.size()), "bytes", gl::Det::measured);
  lab.metric("merge.seconds", merge_s, "s", gl::Det::measured);
  lab.attach("merged.geds", series, gl::Det::measured);
  if (placed != static_cast<int>(merged.views.size()) || merged.views.size() != inputs.size())
    lab.fail("se-replay-merge: " + std::to_string(placed) + " of " + std::to_string(inputs.size()) +
                 " recordings were placed on the timeline",
             "next: read the table's By and Evidence columns, then engine/replay/sync.hpp");
  else if (high - low > 100)
    lab.fail("se-replay-merge: views of one match were placed " + std::to_string(high - low) +
                 " ms apart",
             "next: read client/demos/demo_timeline.cpp's events and paths for a client recording");
  else {
    run_joined(lab, inputs);
    run_trimmed(lab, std::move(inputs));
  }
}

const gl::LabSpec kSpec{
    "se-replay-merge",
    gl::LabKind::sim,
    "game:shooters_edge",
    "cli/demo_formats.hpp (the game's demo writers and view readers) under the engine's "
    "replay/export.hpp and replay/merge.hpp",
    "replay",
    "Does a match file cut into every player's own recording, and do those recordings, merged, "
    "land on one timeline at the same place, whole and with only their common part kept, and play "
    "as one?",
    {
        {"minutes", "1", "the match's length"},
    },
    "--minutes=0.1",
    run,
};
GE_LAB(kSpec);

}  // namespace
