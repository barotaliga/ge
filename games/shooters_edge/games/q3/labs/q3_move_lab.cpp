// LAB `q3-move`: what does Quake III Arena's move (games/shooters_edge/games/q3/defs/q3_move.hpp)
// feel like in numbers, and does every recorded scenario still run as recorded? Four charts off the
// real step and one table: the speed over a run for forward alone, jumps straight on and the strafe
// jumper; the strafe jumper at each command length (the move rounds its velocity after every
// command, so the gain depends on how long a command is); the height of a jump by command length
// (the same rounding makes some lengths jump higher); the recorded stairs and ramps from the
// side; and every recorded scenario's commands, top speed, events and end place, with the whole
// recording attached, so the digest holds the move to the bit.
//
// ge:summary Lab: Quake III Arena's move charted: strafe-jump speed, frame times, jump height
// ge:keywords lab q3 q3-move strafe-jump speed frame-time command-length jump-height apex stairs
// ge:keywords ramp side-view scenarios recording chart rounding snap
// ge:skill classic move labs
// ge:test tests/classic_q3_move_test.cpp
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"

namespace {

namespace gl = ge::lab;
namespace gc = ge::classic;
using ge::core::num::to_fixed;

constexpr float kRest = 24.125f;  // where a standing player's origin rests over a floor at 0

gc::Q3Command cmd(int forward, int right, int up) {
  gc::Q3Command c{};
  c.forward_move = static_cast<int8_t>(forward);
  c.right_move = static_cast<int8_t>(right);
  c.up_move = static_cast<int8_t>(up);
  c.weapon = gc::kQ3Machinegun;
  return c;
}

// One player on the endless floor, stepped by commands of `msec`.
struct Runner {
  gc::Q3World world = gc::q3_flat_world();
  gc::Q3PlayerState ps = gc::q3_spawn_state({0, 0, kRest});
  gc::Q3Move m{};
  int msec = 8;
  void step(gc::Q3Command c) {
    c.server_time = ps.command_time + msec;
    m = {};
    m.cmd = c;
    gc::q3_move(ps, m, world);
  }
  bool grounded() const { return ps.ground_entity != gc::kQ3EntityNone; }
};

std::vector<int> int_list(const std::string& text) {
  std::vector<int> out;
  int v = 0;
  bool any = false;
  for (const char ch : text + ",") {
    if (ch >= '0' && ch <= '9') {
      v = v * 10 + (ch - '0');
      any = true;
    } else if (any) {
      out.push_back(v);
      v = 0;
      any = false;
    }
  }
  return out;
}

void shoot(gl::Lab& lab, const std::string& id, const gl::Chart& chart, const std::string& caption,
           const std::string& look_for) {
  const std::string svg = gl::to_svg(chart.plot);
  lab.attach(id + ".svg", std::vector<uint8_t>(svg.begin(), svg.end()));
  lab.shot(
      {id,
       chart.title,
       caption,
       look_for,
       {{"seconds", lab.arg("seconds")}, {"msec", lab.arg("msec")}, {"rates", lab.arg("rates")}}},
      gl::to_picture(chart.plot));
  lab.note(gl::chart_text(chart, 0));
}

gl::Trace strafe_trace(const std::string& label, double seconds, int msec, double* end) {
  const int n = static_cast<int>(seconds * 1000) / msec;
  const std::vector<float> speeds = gc::q3_strafe_jump_speeds(gc::q3_flat_world(), n, msec);
  gl::Trace t{label, {}, {}};
  for (size_t i = 0; i < speeds.size(); ++i) {
    t.x.push_back(static_cast<double>(i + 1) * msec * 0.001);
    t.y.push_back(speeds[i]);
  }
  if (end) *end = speeds.empty() ? 0 : speeds.back();
  return t;
}

// 1. Forward alone, jumps straight on, and the strafe jumper, at the lab's command length.
void speed_chart(gl::Lab& lab, double seconds, int msec) {
  gl::LineChart c;
  c.frame = {"QUAKE III ARENA: SPEED OVER A RUN",
             "horizontal speed, units a second; commands of " + std::to_string(msec) + " ms",
             "t (s)", "speed (u/s)"};
  c.spikes = false;
  const int n = static_cast<int>(seconds * 1000) / msec;
  for (const bool hop : {false, true}) {
    Runner r;
    r.msec = msec;
    gl::Trace t{hop ? "jump on every landing, view straight" : "forward held", {}, {}};
    double top = 0;
    for (int i = 0; i < n; ++i) {
      r.step(cmd(127, 0, hop && r.grounded() && i * msec >= 400 ? 127 : 0));
      t.x.push_back((i + 1) * msec * 0.001);
      t.y.push_back(r.m.xy_speed);
      top = r.m.xy_speed > top ? r.m.xy_speed : top;
    }
    lab.metric(hop ? "hops.top-speed" : "run.top-speed", top, "u/s");
    c.traces.push_back(std::move(t));
  }
  double end = 0;
  c.traces.push_back(strafe_trace("strafe jumps: forward and a side, view at the best angle",
                                  seconds, msec, &end));
  lab.metric("strafe.end-speed", end, "u/s");
  c.rules = {static_cast<double>(gc::kQ3DefaultSpeed)};
  shoot(lab, "speed", gl::line_chart(c),
        "A player's horizontal speed on an endless floor: forward held; forward with a jump on "
        "every landing and the view held straight; and the strafe jumper, who holds forward and a "
        "side, jumps on every landing, changes side each jump and turns the view to the angle "
        "that adds the most. The dashed line is the run speed, 320.",
        "the run and the straight hops sit on 320 (the hops dip a hair at each landing: one step "
        "of friction); the strafe jumper climbs past it all the way, fastest at first");
}

// 2. The strafe jumper by command length.
void rates_chart(gl::Lab& lab, double seconds, const std::vector<int>& rates) {
  gl::LineChart c;
  c.frame = {"QUAKE III ARENA: THE STRAFE JUMPER BY COMMAND LENGTH",
             "horizontal speed, units a second; one line a command length", "t (s)", "speed (u/s)"};
  c.spikes = false;
  for (const int msec : rates) {
    if (msec < 1 || msec > 66) continue;
    double end = 0;
    c.traces.push_back(
        strafe_trace(std::to_string(msec) + " ms (" + to_fixed(1000.0 / msec, 0) + " a second)",
                     seconds, msec, &end));
    lab.metric("strafe." + std::to_string(msec) + "ms.end-speed", end, "u/s");
  }
  c.rules = {static_cast<double>(gc::kQ3DefaultSpeed)};
  shoot(lab, "rates", gl::line_chart(c),
        "The same strafe jumper stepped by commands of each length. The move takes its gain a "
        "command at a time and rounds the velocity to whole units after each, so the speed a "
        "player reaches depends on how often their client sends a command.",
        "every line climbs past 320; the lines of 8 ms and longer stay within a few percent of "
        "each other, 8 ms a little ahead by the end; the 3 ms line falls behind after three "
        "seconds (its additions are under a unit a command, and the rounding eats part of them)");
}

// 3. One jump's top by command length.
void jump_chart(gl::Lab& lab) {
  gl::LineChart c;
  c.frame = {"QUAKE III ARENA: A JUMP'S HEIGHT BY COMMAND LENGTH",
             "the highest the origin rises over where it stood, units", "command length (ms)",
             "height (u)"};
  c.points = true;
  c.spikes = false;
  gl::Trace t{"one jump from rest", {}, {}};
  double lowest = 1e9, highest = 0;
  for (int msec = 2; msec <= 50; ++msec) {
    Runner r;
    r.msec = msec;
    r.step(cmd(0, 0, 0));
    r.step(cmd(0, 0, 127));
    double top = 0;
    for (int i = 0; i < 2000 / msec && !r.grounded(); ++i) {
      const double h = static_cast<double>(r.ps.origin[2]) - kRest;
      top = h > top ? h : top;
      r.step(cmd(0, 0, 0));
    }
    t.x.push_back(msec);
    t.y.push_back(top);
    lowest = top < lowest ? top : lowest;
    highest = top > highest ? top : highest;
    if (msec == 8 || msec == 13 || msec == 16 || msec == 33)
      lab.metric("jump." + std::to_string(msec) + "ms.height", top, "u");
  }
  lab.metric("jump.lowest", lowest, "u");
  lab.metric("jump.highest", highest, "u");
  c.traces.push_back(std::move(t));
  c.rules = {270.0 * 270.0 / (2 * 800.0)};
  shoot(lab, "jump", gl::line_chart(c),
        "How high one jump from rest carries a player, by the length of the commands it is "
        "stepped with. The jump gives 270 up against a gravity of 800, which is 45.6 units on "
        "paper (the dashed line); the move rounds the velocity after every command, and whether "
        "the fall's share of a command rounds up or down decides what each length really gets.",
        "the points scatter round the dashed line and do not lie on it, wider the shorter the "
        "command: 3 ms jumps 9 units higher than the paper figure and 2 ms 9 lower, 8 ms 3 higher; "
        "past 20 ms every length is within a unit of it");
}

// What the recorded scenarios did, watched through the stepper.
struct Watch {
  struct Row {
    std::string name;
    int commands = 0;
    int32_t ms = 0;
    float top = 0;
    int32_t events = 0;
    gc::Q3PlayerState end{};
    std::vector<double> x, z;
  };
  std::vector<Row> rows;
  static void begin(void* ctx, const char* scenario) {
    auto* w = static_cast<Watch*>(ctx);
    w->rows.push_back({});
    w->rows.back().name = scenario;
  }
  static void step(void* ctx, gc::Q3PlayerState& ps, gc::Q3Move& m, const gc::Q3World& world) {
    auto* w = static_cast<Watch*>(ctx);
    const int32_t before = ps.command_time;
    gc::q3_move(ps, m, world);
    Row& r = w->rows.back();
    ++r.commands;
    r.ms += ps.command_time - before;
    r.top = m.xy_speed > r.top ? m.xy_speed : r.top;
    r.events = ps.event_sequence;
    r.end = ps;
    r.x.push_back(ps.origin[0]);
    r.z.push_back(ps.origin[2]);
  }
};

// 4 and 5. The recorded scenarios: the stairs and ramps from the side, and the table.
void scenarios(gl::Lab& lab) {
  std::string error;
  const auto course = gc::q3_move_course(&error);
  if (!course) {
    lab.fail("the scenarios' course could not be built: " + error,
             "next: run tests/classic_q3_move_test, which builds the same course");
    return;
  }
  Watch watch;
  const std::vector<std::string> lines =
      gc::q3_move_recording(course->world(), {&watch, Watch::step, Watch::begin});
  // The whole recording goes into the digest as a file of the run.
  std::vector<uint8_t> text;
  for (const std::string& l : lines) {
    text.insert(text.end(), l.begin(), l.end());
    text.push_back('\n');
  }
  lab.attach("recording.txt", std::move(text));

  gl::LineChart c;
  c.frame = {"QUAKE III ARENA: STAIRS AND RAMPS FROM THE SIDE",
             "the origin's height against its place along the course, units", "x (u)", "z (u)"};
  c.spikes = false;
  gl::LabTable table{"every recorded scenario",
                     {"scenario", "commands", "seconds", "top speed u/s", "events", "end x",
                      "end y", "end z", "on ground"},
                     {}};
  int commands = 0;
  for (const Watch::Row& r : watch.rows) {
    commands += r.commands;
    table.rows.push_back(
        {r.name, std::to_string(r.commands), to_fixed(r.ms * 0.001, 2), to_fixed(r.top, 1),
         std::to_string(r.events), to_fixed(r.end.origin[0], 2), to_fixed(r.end.origin[1], 2),
         to_fixed(r.end.origin[2], 2), r.end.ground_entity == gc::kQ3EntityNone ? "no" : "yes"});
    const char* label = r.name == "stairs"        ? "stairs of 4, 8, 16 and 18, then 24"
                        : r.name == "gentle-ramp" ? "a rise of 1 in 4"
                        : r.name == "steep-ramp"  ? "a rise of 2 in 1"
                                                  : nullptr;
    if (label) c.traces.push_back({label, r.x, r.z});
  }
  lab.table(table);
  lab.metric("scenarios", static_cast<double>(watch.rows.size()), "count");
  lab.metric("commands", commands, "count");
  lab.metric("recording.lines", static_cast<double>(lines.size()), "count");
  shoot(lab, "course", gl::line_chart(c),
        "Three of the recorded scenarios from the side, the origin's height against x. The "
        "stairs' player runs up rises of 4, 8, 16 and 18 units and is stopped by one of 24, runs "
        "back and returns walking, then jumping; the gentle ramp is run up, backed down and "
        "jumped up; the steep one is run at and jumped at.",
        "the stairs' line climbs in four steps to 70 and never reaches 94 without a jump; the "
        "gentle ramp's line is a straight slope to 72; the steep ramp's line rises a little way "
        "and falls back, never resting on the slope");
}

void run(gl::Lab& lab) {
  const double seconds = lab.arg_num("seconds");
  const int msec = static_cast<int>(lab.arg_num("msec"));
  if (msec < 1 || msec > 66 || seconds <= 0) {
    lab.fail("--msec must be 1..66 and --seconds above 0",
             "next: run with the defaults (--msec=8 --seconds=8)");
    return;
  }
  speed_chart(lab, seconds, msec);
  rates_chart(lab, seconds, int_list(lab.arg("rates")));
  jump_chart(lab);
  scenarios(lab);
}

const gl::LabSpec kSpec{
    "q3-move",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/games/q3/defs/q3_move.hpp (Quake III Arena's player move), "
    "q3_move_scenarios.hpp",
    "classic",
    "How fast does Quake III Arena's move let a strafe jumper go, at which command length, how "
    "high does it jump, and does every recorded scenario still run as recorded?",
    {
        {"seconds", "8", "the length of each run on the endless floor"},
        {"msec", "8", "the command length of the speed chart, ms (1..66)"},
        {"rates", "3,8,13,16,33", "the command lengths of the rates chart, ms"},
    },
    "--seconds=3 --rates=8,16",
    run,
};
GE_LAB(kSpec);

}  // namespace
