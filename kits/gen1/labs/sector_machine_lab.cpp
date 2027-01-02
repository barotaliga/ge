// LAB `sector-machine`: what every kind of line starts, on a small map with a line of each kind and
// rooms for each to move (stock/rooms_course.hpp). The map is a row of rooms, so it is drawn from
// the side: its floors and ceilings before, and how they move over time once a line is set off. The
// table counts what each kind changes, and says whether that is what the original game did
// (tests/golden/gen1_stock_rooms.txt). `--kind=<n>` writes every change of one kind down, to be
// laid beside the original's own list; `--archive=<file>` writes the map for the original to load.
//
// ge:summary Lab: every line kind set off on a small map, drawn from the side and over time
// ge:keywords lab sector machine door lift crusher stairs line-kind side-view changes original
// ge:skill gen1 sectors labs
// ge:test tests/gen1_stock_rooms_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "gen1/stock/line_rows.hpp"
#include "gen1/stock/rooms_course.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"

namespace {

namespace g1 = ge::gen1;
namespace lab = ge::lab;

constexpr int kTics = 600;
constexpr double kTicsASecond = 35;

double units(int raw) { return raw / 65536.0; }

struct Heights {
  std::vector<std::array<double, 2>> at;  // floor and ceiling by room
};

Heights at_start(const g1::Map& map) {
  Heights h;
  for (const auto& room : map.form.rooms)
    h.at.push_back({units(room.floor.height.raw), units(room.ceiling.height.raw)});
  return h;
}

// Both planes of the rooms that move, over time.
std::vector<lab::Trace> over_time(const std::vector<std::string>& told, const Heights& start) {
  std::map<std::string, lab::Trace> moving;
  for (const std::string& line : told) {
    std::istringstream words(line);
    int tic = 0, room = 0, raw = 0;
    std::string of, what;
    words >> tic >> of >> room >> what;
    if (of != "room" || (what != "floor" && what != "ceiling")) continue;
    words >> raw;
    const std::string name = "room " + std::to_string(room) + " " + what;
    lab::Trace& trace = moving[name];
    if (trace.x.empty()) trace = {name, {0}, {start.at[size_t(room)][what == "ceiling" ? 1 : 0]}};
    const double before = (tic - 1) / kTicsASecond;
    if (trace.x.back() < before) {
      trace.y.push_back(trace.y.back());
      trace.x.push_back(before);
    }
    trace.x.push_back(tic / kTicsASecond);
    trace.y.push_back(units(raw));
  }
  std::vector<lab::Trace> traces;
  for (auto& [name, trace] : moving) {
    trace.x.push_back(kTics / kTicsASecond);
    trace.y.push_back(trace.y.back());
    traces.push_back(std::move(trace));
  }
  return traces;
}

lab::LineChart from_the_side(const g1::Map& map) {
  lab::LineChart chart;
  chart.frame = {"THE ROOMS FROM THE SIDE", "west to east, before any line is set off", "x (units)",
                 "height (units)"};
  chart.spikes = false;
  lab::Trace floor{"floors", {}, {}}, ceiling{"ceilings", {}, {}};
  for (size_t i = 0; i < map.form.rooms.size(); i++) {
    const auto& box = map.form.room_groups[i].box;
    const auto& room = map.form.rooms[i];
    for (const int x : {box.left.raw, box.right.raw}) {
      floor.x.push_back(units(x));
      floor.y.push_back(units(room.floor.height.raw));
      ceiling.x.push_back(units(x));
      ceiling.y.push_back(units(room.ceiling.height.raw));
    }
  }
  chart.traces = {floor, ceiling};
  return chart;
}

// The digests of the original's runs of one line, by its kind.
std::map<int, g1::CourseDigest> originals(const std::string& path) {
  std::map<int, g1::CourseDigest> kept;
  std::ifstream in(path);
  for (std::string text; std::getline(in, text);) {
    std::istringstream row(text);
    std::string course, act, more;
    int tics = 0;
    g1::CourseDigest d;
    row >> course >> tics >> d.lines >> std::hex >> d.digest >> std::dec >> act;
    if (course == "aside" && tics == kTics && !(row >> more)) kept[std::atoi(act.c_str())] = d;
  }
  return kept;
}

void draw(lab::Lab& l, const g1::Map& map, int kind) {
  const auto told = g1::run_rooms_course(map, {{35, g1::course_line(map, kind)}}, kTics);
  const std::string name = "kind-" + std::to_string(kind);
  lab::LineChart chart;
  chart.frame = {"LINE KIND " + std::to_string(kind) + ", SET OFF AFTER A SECOND",
                 std::to_string(told.size()) + " changes in all", "time (s)", "height (units)"};
  chart.traces = over_time(told, at_start(map));
  chart.spikes = false;
  if (chart.traces.empty()) return;
  l.shot({name,
          "WHAT LINE KIND " + std::to_string(kind) + " MOVES",
          "Floors and ceilings of the rooms it starts, over " + std::to_string(kTics) + " tics.",
          "Every plane moves at one speed and ends where a neighbour or its order says.",
          {{"changes", std::to_string(told.size())}}},
         lab::to_picture(lab::line_chart(chart).plot));
}

void run(lab::Lab& l) {
  const g1::Map map = g1::rooms_course(g1::CourseStart::aside);
  if (const std::string path = l.arg("archive"); !path.empty()) {
    const auto bytes = g1::course_archive(map, "E1M1");
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  }
  if (const int kind = int(l.arg_num("kind")); kind != 0) {
    lab::LabTable changes{"changes", {"change"}, {}};
    for (std::string& line : g1::run_rooms_course(map, {{35, g1::course_line(map, kind)}}, kTics))
      changes.rows.push_back({std::move(line)});
    l.table(std::move(changes));
    draw(l, map, kind);
    return;
  }
  l.shot({"rooms",
          "THE ROW OF ROOMS",
          "A lift, doors, stairs and a ring, seen from the side.",
          "Each room has floors and ceilings of its own, and doors stand shut.",
          {{"rooms", std::to_string(map.form.rooms.size())}}},
         lab::to_picture(lab::line_chart(from_the_side(map)).plot));
  const auto kept = originals(l.arg("golden"));
  lab::LabTable kinds{"kinds", {"kind", "changes", "as the original"}, {}};
  int same = 0, differ = 0;
  for (const auto& [kind, original] : kept) {
    const auto told = g1::run_rooms_course(map, {{35, g1::course_line(map, kind)}}, kTics);
    const bool as = g1::digest_of(told) == original;
    (as ? same : differ)++;
    kinds.rows.push_back({std::to_string(kind), std::to_string(told.size()), as ? "yes" : "NO"});
  }
  l.metric("kinds-same", same, "count");
  l.metric("kinds-differ", differ, "count");
  l.table(std::move(kinds));
  for (const int kind : {1, 62, 25, 8, 9}) draw(l, map, kind);  // door, lift, crusher, stairs, ring
}

const lab::LabSpec kSpec{
    "sector-machine",
    lab::LabKind::scenario,
    "plugin:gen1",
    "kits/sectors/movers.hpp and kits/gen1/stock (line and room kinds)",
    "gen1",
    "What does each kind of line move, and is it what the original game moved?",
    {{"kind", "0", "one line kind: every change it makes, written down"},
     {"golden", "tests/golden/gen1_stock_rooms.txt", "the original's digests"},
     {"archive", "", "write the map as an added archive to this file"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
