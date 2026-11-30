// The shooter tool's `pmove` command (pmove_tool.hpp).
//
// ge:summary The pmove command's body: scenarios listed, one replayed, its table and charts
// ge:keywords pmove tool trajectory recording scenario replay replay_row chart svg png json
// ge:skill shooter agent-interface
// ge:test tests/shooter_pmove_tool_test.cpp
#include "shooter/pmove_tool.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/json_write.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/plot.hpp"
#include "lab/png.hpp"
#include "shooter/recording.hpp"
#include "shooter/row_recording.hpp"

namespace ge::shooter {

namespace {

using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;
using core::num::to_fixed;

constexpr float kErrorFloor = 1e-7f;  // the error chart's log scale draws 0 here
constexpr std::string_view kDefaultRecording = "tests/golden/shooter_recording.txt";

struct Args {
  std::string command;
  std::vector<std::string> words;
  std::string recording{kDefaultRecording};
  std::string chart;
  int every = 0;  // 0: as many as keep the table near 40 lines
};

// A number as JSON at `digits` places (to_fixed's text is valid JSON for a finite value).
std::string num(double v, int digits) { return to_fixed(v, digits); }

std::string vec(const Vec3f& v) { return json_arr({num(v.x, 4), num(v.y, 4), num(v.z, 4)}); }

int fail(std::ostream& out, int code, const std::string& error) {
  out << json_obj({{"error", json_str(error)}}) << "\n";
  return code;
}

bool read_recording(const std::string& path, Recording& rec, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "cannot read the recording " + path +
            "; next: run from the repository's root, or pass --recording=<file> (the format: "
            "plugins/shooter/recording.hpp)";
    return false;
  }
  std::stringstream ss;
  ss << in.rdbuf();
  std::string why;
  if (!parse_recording(ss.str(), rec, why)) {
    error = path + ": " + why + "; next: fix that line (the format: plugins/shooter/recording.hpp)";
    return false;
  }
  return true;
}

int list(std::ostream& out, const Args& a, const Recording& rec) {
  std::vector<std::string> rows;
  rows.reserve(rec.scenarios.size());
  for (const RecordedScenario& sc : rec.scenarios)
    rows.push_back(json_obj({{"name", json_str(sc.name)},
                             {"scene", json_str(rec.scenes[static_cast<size_t>(sc.scene)].name)},
                             {"commands", json_num(static_cast<long long>(sc.lines.size()))},
                             {"row", json_bool(row_covers(sc))}}));
  out << json_obj({{"recording", json_str(a.recording)}, {"scenarios", json_arr(rows)}}) << "\n";
  return 0;
}

// The charts: the path from above and from the side (the recording, the classic move, the
// engine's row), and both errors by command; each as SVG and PNG at `<prefix>-<view>`.
std::vector<std::string> write_charts(const std::string& prefix, const RecordedScenario& sc,
                                      const ReplayResult& classic, const RowReplay& row,
                                      std::string& error) {
  lab::Trace rec_top{"recorded", {}, {}}, cls_top{"classic move", {}, {}},
      row_top{"engine row", {}, {}};
  lab::Trace rec_side = rec_top, cls_side = cls_top, row_side = row_top;
  auto add = [](lab::Trace& top, lab::Trace& side, const Vec3f& o) {
    top.x.push_back(o.x);
    top.y.push_back(o.y);
    side.x.push_back(o.x);
    side.y.push_back(o.z);
  };
  add(rec_top, rec_side, sc.start.origin);
  add(cls_top, cls_side, sc.start.origin);
  add(row_top, row_side, sc.start.origin);
  lab::Trace cls_err{"classic move, position (u)", {}, {}},
      row_err{"engine row run, position (u)", {}, {}};
  for (size_t i = 0; i < sc.lines.size(); i++) {
    add(rec_top, rec_side, sc.lines[i].after.origin);
    if (i < classic.lines.size()) {
      add(cls_top, cls_side, classic.lines[i].ours.origin);
      cls_err.x.push_back(sc.lines[i].index);
      cls_err.y.push_back(std::max(classic.lines[i].position_error, kErrorFloor));
    }
    if (i < row.run.lines.size()) {
      add(row_top, row_side, row.run.lines[i].ours.origin);
      row_err.x.push_back(sc.lines[i].index);
      row_err.y.push_back(std::max(row.run.lines[i].position_error, kErrorFloor));
    }
  }
  const std::string sub = sc.name + ", " + std::to_string(sc.lines.size()) + " commands";
  const std::string over = sub + "; where the paths agree the last drawn hides the others";
  struct View {
    std::string name;
    lab::LineChart chart;
  };
  std::vector<View> views(3);
  views[0].name = "top";
  views[0].chart.frame = {"FROM ABOVE: the origin's path", over, "x (units)", "y (units)"};
  views[0].chart.traces = {rec_top, cls_top, row_top};
  views[1].name = "side";
  views[1].chart.frame = {"FROM THE SIDE: the origin's height", over, "x (units)", "z (units)"};
  views[1].chart.traces = {rec_side, cls_side, row_side};
  views[2].name = "error";
  views[2].chart.frame = {"POSITION ERROR against the recording",
                          sub + "; the dashed line is the tolerance, 0 drawn at 1e-7", "command",
                          "error (units, log)"};
  views[2].chart.log_y = true;
  views[2].chart.traces = {cls_err, row_err};
  views[2].chart.rules = {kPositionTolerance};
  std::vector<std::string> files;
  std::error_code ec;
  if (const auto dir = std::filesystem::path(prefix).parent_path(); !dir.empty())
    std::filesystem::create_directories(dir, ec);
  for (View& v : views) {
    v.chart.spikes = false;
    const lab::Chart c = lab::line_chart(v.chart);
    const std::string svg = prefix + "-" + v.name + ".svg", png = prefix + "-" + v.name + ".png";
    std::ofstream(svg, std::ios::binary) << lab::to_svg(c.plot);
    if (!lab::write_png(png, lab::to_picture(c.plot))) {
      error = "cannot write " + png + "; next: pass --chart=<prefix> in a folder you can write";
      return {};
    }
    files.push_back(svg);
    files.push_back(png);
  }
  return files;
}

int run_one(std::ostream& out, const Args& a, const Recording& rec) {
  const std::string& name = a.words[0];
  const auto it = std::find_if(rec.scenarios.begin(), rec.scenarios.end(),
                               [&](const RecordedScenario& s) { return s.name == name; });
  if (it == rec.scenarios.end())
    return fail(out, 1,
                "no scenario '" + name + "' in " + a.recording +
                    "; next: pmove (with no scenario) lists the recording's scenarios");
  const RecordedScenario& sc = *it;
  const ReplayResult classic = replay(rec, sc);
  const RowReplay row = replay_row(rec, sc);
  const bool covered = row_covers(sc);

  // The table: one line in `every`, and the worst lines of each measure always.
  const size_t n = sc.lines.size();
  const int every = a.every > 0 ? a.every : std::max(1, static_cast<int>((n + 39) / 40));
  std::vector<std::string> lines;
  for (size_t i = 0; i < n; i++) {
    const RecordedLine& l = sc.lines[i];
    const bool worst =
        l.index == classic.worst_position_line || l.index == classic.worst_velocity_line ||
        l.index == row.run.worst_position_line || l.index == row.run.worst_velocity_line;
    if (i % static_cast<size_t>(every) != 0 && i + 1 != n && !worst) continue;
    std::vector<std::pair<std::string, std::string>> m{{"cmd", json_num(l.index)},
                                                       {"msec", json_num(l.cmd.msec)},
                                                       {"origin", vec(l.after.origin)},
                                                       {"velocity", vec(l.after.velocity)},
                                                       {"onground", json_bool(l.after.onground)}};
    if (i < classic.lines.size()) {
      m.emplace_back("classic_position_error", num(classic.lines[i].position_error, 6));
      m.emplace_back("classic_velocity_error", num(classic.lines[i].velocity_error, 6));
      m.emplace_back("classic_ok", json_bool(classic.lines[i].ok));
    }
    if (i < row.run.lines.size()) {
      m.emplace_back("row_position_error", num(row.run.lines[i].position_error, 6));
      m.emplace_back("row_velocity_error", num(row.run.lines[i].velocity_error, 6));
      m.emplace_back("row_ok", json_bool(row.run.lines[i].ok));
    }
    lines.push_back(json_obj(m));
  }

  std::vector<std::string> charts;
  if (!a.chart.empty()) {
    std::string error;
    charts = write_charts(a.chart, sc, classic, row, error);
    if (charts.empty()) return fail(out, 1, error);
  }
  auto measure = [](const ReplayResult& r, int discrete) {
    return json_obj({{"worst_position", num(r.max_position_error, 6)},
                     {"worst_position_cmd", json_num(r.worst_position_line)},
                     {"worst_velocity", num(r.max_velocity_error, 6)},
                     {"worst_velocity_cmd", json_num(r.worst_velocity_line)},
                     {"failed", json_num(r.failed)},
                     {"discrete", json_num(discrete)}});
  };
  std::vector<std::string> chart_files;
  chart_files.reserve(charts.size());
  for (const std::string& f : charts) chart_files.push_back(json_str(f));
  out << json_obj({{"scenario", json_str(sc.name)},
                   {"scene", json_str(rec.scenes[static_cast<size_t>(sc.scene)].name)},
                   {"recording", json_str(a.recording)},
                   {"commands", json_num(static_cast<long long>(n))},
                   {"tolerance", json_obj({{"position", num(kPositionTolerance, 2)},
                                           {"velocity", num(kVelocityTolerance, 2)}})},
                   {"classic", measure(classic, 0)},
                   {"row_covers", json_bool(covered)},
                   {"row_step", measure(row.step, row.step_discrete)},
                   {"row_run", measure(row.run, row.run_discrete)},
                   {"every", json_num(every)},
                   {"lines", json_arr(lines)},
                   {"charts", json_arr(chart_files)}})
      << "\n";
  return 0;
}

const char* const kHelp =
    "shooter pmove [<scenario>] [--recording=<file>] [--every=<n>] [--chart=<prefix>]\n"
    "  no scenario: the recording's scenarios; a scenario: its path and errors, line by line\n";

}  // namespace

int shooter_tool_main(int argc, const char* const* argv, std::ostream& out) {
  Args a;
  for (int i = 1; i < argc; i++) {
    const std::string s = argv[i];
    if (s.starts_with("--")) {
      const size_t eq = s.find('=');
      const std::string key = s.substr(2, eq == std::string::npos ? std::string::npos : eq - 2);
      const std::string value = eq == std::string::npos ? std::string() : s.substr(eq + 1);
      if (key == "recording" && !value.empty()) {
        a.recording = value;
      } else if (key == "chart" && !value.empty()) {
        a.chart = value;
      } else if (key == "every" && !value.empty()) {
        a.every = std::atoi(value.c_str());
        if (a.every < 1) return fail(out, 2, "--every takes a whole number of 1 or more");
      } else {
        return fail(out, 2, "unknown flag " + s + "; next: " + kHelp);
      }
    } else if (a.command.empty()) {
      a.command = s;
    } else {
      a.words.push_back(s);
    }
  }
  if (a.command == "help" || a.command.empty()) {
    out << kHelp;
    return a.command.empty() ? 2 : 0;
  }
  if (a.command != "pmove") return fail(out, 2, "unknown command " + a.command + "; " + kHelp);
  if (a.words.size() > 1) return fail(out, 2, "pmove takes one scenario at most");
  Recording rec;
  std::string error;
  if (!read_recording(a.recording, rec, error)) return fail(out, 1, error);
  return a.words.empty() ? list(out, a, rec) : run_one(out, a, rec);
}

}  // namespace ge::shooter
