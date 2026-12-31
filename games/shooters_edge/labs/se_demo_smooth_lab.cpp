// LAB `se-demo-smooth`: IS A PLAYED DEMO SMOOTH? A recording played the window's way
// (timedemo.hpp's paced `playdemo_step`) at a display's picture rate, three ways: each picture
// showing the newest frame read (`demo_lerp 0`), each drawn on a straight line between the last
// two frames read (`demo_lerp 1`), and each on the curve through the frames either side
// (demo_lerp.hpp, `demo_lerp 2`, the default). By default the demo is a multiview match written in
// code (demo_write.hpp: a player walking a circle at a steady 320 units a second, recorded at 77
// frames a second as a modern server writes them, a second one standing); `--file=<path>` reads a
// real one (plain, packed or in an archive), `--track=<slot>` picks the view's player, `--speed`
// plays it slower or faster.
//
// What it shows: per picture, how far the view's eye moved on the plan (a steady walk should move
// it the same each picture; a picture that repeats the last frame moves it 0 and the next one
// twice as far), as a chart of a stretch of pictures each way and a table: the mean step, its
// spread, the mean change from one step to the next (the judder), the share of pictures that
// stood still while the player walked (repeats), and the pictures drawn between frames. A third
// chart is the eye's x over the same stretch: a staircase each way. A second table counts the same
// for every other player and thing, and the view's turn; the worst tick (the change of step that
// 99 pictures of 100 stay under) is what tells the curve from the line. Everything is
// deterministic.
//
// ge:summary Lab: a demo played at a display's rate with and without drawing between its frames
// ge:keywords lab se-demo-smooth demo smooth lerp interpolation judder stutter jerky repeat
// ge:keywords playdemo demo_lerp multiview mvd picture-rate step-length
// ge:skill shooter labs
// ge:test tests/shooters_edge_demo_lerp_test.cpp
// Its fixtures are Quake's (its rules, maps or recordings): a build without Quake has no such lab
// (SE_GAMES).
#if SE_BUILT_Q1
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

#include <fstream>
#include <iterator>

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
using ge::core::num::to_fixed;

// One play of the demo: per picture, the clock, the eye on the plan, and whether it was between.
struct Play {
  std::vector<double> clock, x, y, step;
  int64_t between = 0;
  int64_t snapped = 0;  // players and entities a rule drew at the newer frame, summed
  // The others (every player and entity but the view's own): per picture, the steps of the ones
  // moving, summed up as the eye's are.
  int64_t others = 0, others_repeats = 0;
  std::vector<double> others_ticks, turn_ticks;  // every change of step, of turn
  double others_judder = 0, others_step = 0;
  // The other players alone (no shot, no nail, no door): the same sums.
  int64_t players = 0;
  std::vector<double> players_ticks;
  double players_judder = 0, players_step = 0;
  double turn_judder = 0;  // the view's yaw: the mean change of its turn a picture, degrees
  int64_t turns = 0;
};

// One other's last pictures: where it was and its last two steps.
struct Other {
  bool have = false;
  double x = 0, y = 0, z = 0, step = -1, before = -1;
};

struct Numbers {
  double mean = 0, spread = 0, judder = 0, repeats = 0;
  double tick = 0;  // the change of step 99 of 100 pictures stay under: the ticks a curve removes
};

// The value 99 of 100 of `v` stay under (0 when empty); `v` is reordered.
double most(std::vector<double>& v) {
  if (v.empty()) return 0;
  const size_t at = std::min(v.size() - 1, v.size() * 99 / 100);
  std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(at), v.end());
  return v[at];
}

// A steady walk round a circle of `radius` units at `speed` units a second, `fps` frames a
// second for `seconds`, as a match: the walker in slot 0, a second player standing in slot 1.
cl::MatchScript walk(double fps, double seconds) {
  cl::MatchScript m;
  m.frame_s = static_cast<float>(1.0 / fps);
  m.frames = static_cast<int>(seconds * fps);
  m.players.resize(2);
  m.players[0].name = "walker";
  m.players[1].name = "stander";
  constexpr double kRadius = 384, kSpeed = 320;
  for (int f = 0; f < m.frames; f++) {
    // The milliseconds byte is whole: the clock a frame is f * whole-ms, as the reader sums it.
    const double t = f * std::floor(1000.0 / fps) / 1000.0;
    const double a = t * kSpeed / kRadius;
    // Whole eighths of a unit, as the wire carries them.
    const auto eighth = [](double v) { return static_cast<float>(std::round(v * 8) / 8); };
    m.players[0].origins.push_back({eighth(512 + kRadius * ge::core::libm::cos(a)),
                                    eighth(512 + kRadius * ge::core::libm::sin(a)), 24});
    m.players[1].origins.push_back({512, 512, 24});
  }
  return m;
}

// `how`: 0 each frame as read, 1 straight between frames, 2 with the speed carried across them.
bool play(std::vector<uint8_t> bytes, int track, int how, double fps, double speed, Play& out,
          std::string& error) {
  const bool smooth = how != 0;
  cl::Timedemo t;
  if (!cl::open_demo(std::move(bytes), t.demo, error)) return false;
  t.start = t.demo;
  t.active = true;
  t.paced = true;
  t.smooth = smooth;
  t.lerp.curve = how >= 2;
  t.demo.track = track;
  double px = 0, py = 0;
  bool have = false;
  std::vector<Other> others;
  double yaw = 0, turn = 0;
  int yaws = 0;
  // One other's picture: its step beside its last two, counted while it moves.
  const auto other = [&](size_t slot, const cl::DemoEntity& e, bool player) {
    if (slot >= others.size()) others.resize(slot + 1);
    Other& o = others[slot];
    if (!e.present) {
      o = Other{};
      return;
    }
    const double dx = e.origin.x - o.x, dy = e.origin.y - o.y, dz = e.origin.z - o.z;
    const double step = o.have ? std::sqrt(dx * dx + dy * dy + dz * dz) : -1;
    o.x = e.origin.x, o.y = e.origin.y, o.z = e.origin.z;
    o.have = true;
    if (step > 200) {  // a teleport, a respawn
      o.step = o.before = -1;
      return;
    }
    // Moving through three pictures (a stop or a start is not a judder): the middle one judged.
    if (step >= 0 && o.step >= 0 && o.before >= 0 &&
        (o.before > 0.5 || o.step > 0.5 || step > 0.5)) {
      out.others++;
      out.others_step += o.step;
      out.others_judder += std::fabs(o.step - o.before);
      out.others_ticks.push_back(std::fabs(o.step - o.before));
      if (o.step < 1e-6) out.others_repeats++;
      if (player) {
        out.players++;
        out.players_step += o.step;
        out.players_judder += std::fabs(o.step - o.before);
        out.players_ticks.push_back(std::fabs(o.step - o.before));
      }
    }
    o.before = o.step;
    o.step = step;
  };
  for (int64_t i = 0; i < 4'000'000; i++) {
    const cl::TimedemoStep st = cl::playdemo_step(t, 1.0 / fps, speed, error);
    if (st == cl::TimedemoStep::error) return false;
    if (st == cl::TimedemoStep::end) break;
    if (st == cl::TimedemoStep::new_level) {
      have = false;
      others.clear();
      yaws = 0;
    }
    const cl::DemoState& d = cl::demo_drawn(t);
    if (d.map.empty() || d.intermission) continue;
    for (size_t k = 0; k < d.players.size(); k++)
      if (static_cast<int>(k) != d.player) other(k, d.players[k], true);
    // A single recording's players are its first entities.
    const bool single = d.format == cl::DemoFormat::single;
    for (size_t n = 1; n < d.entities.size(); n++)
      if (static_cast<int>(n) != d.view_entity)
        other(d.players.size() + n, d.entities[n], single && static_cast<int>(n) <= d.max_clients);
    {
      double now = d.angles.y - yaw;
      while (now > 180) now -= 360;
      while (now < -180) now += 360;
      if (yaws >= 2 && std::fabs(now) < 60 && std::fabs(turn) < 60 &&
          (std::fabs(now) > 0.05 || std::fabs(turn) > 0.05)) {
        out.turn_judder += std::fabs(now - turn);
        out.turn_ticks.push_back(std::fabs(now - turn));
        out.turns++;
      }
      turn = now;
      yaw = d.angles.y;
      yaws++;
    }
    const double x = d.eye.x, y = d.eye.y;
    const double step = have ? ge::core::hypot(x - px, y - py) : 0;
    px = x;
    py = y;
    if (!have || step > 200) {  // a level's first picture, a respawn, a teleport: no step
      have = true;
      continue;
    }
    out.clock.push_back(static_cast<double>(i + 1) / fps);  // the picture's own time
    out.x.push_back(x);
    out.y.push_back(y);
    out.step.push_back(step);
    if (smooth && t.lerp.f < 1) out.between++;
    if (smooth) out.snapped += t.lerp.snapped;
  }
  return true;
}

// The steps of the pictures where the player was walking (the step or its neighbours moved).
Numbers numbers(const Play& p) {
  Numbers n;
  std::vector<double> walking, ticks;
  int64_t repeats = 0, judder_n = 0;
  double judder = 0;
  for (size_t i = 1; i + 1 < p.step.size(); i++) {
    const bool moving = p.step[i - 1] > 0.5 || p.step[i] > 0.5 || p.step[i + 1] > 0.5;
    if (!moving) continue;
    walking.push_back(p.step[i]);
    if (p.step[i] < 1e-6) repeats++;
    judder += std::fabs(p.step[i] - p.step[i - 1]);
    ticks.push_back(std::fabs(p.step[i] - p.step[i - 1]));
    judder_n++;
  }
  if (walking.empty()) return n;
  for (double s : walking) n.mean += s;
  n.mean /= static_cast<double>(walking.size());
  for (double s : walking) n.spread += (s - n.mean) * (s - n.mean);
  n.spread = std::sqrt(n.spread / static_cast<double>(walking.size()));
  n.judder = judder_n > 0 ? judder / static_cast<double>(judder_n) : 0;
  n.repeats = static_cast<double>(repeats) / static_cast<double>(walking.size());
  n.tick = most(ticks);
  return n;
}

void run(gl::Lab& lab) {
  const std::string file = lab.arg("file");
  const double fps = std::max(1.0, lab.arg_num("fps"));
  const double speed = std::max(0.01, lab.arg_num("speed"));
  const double rec_fps = std::max(1.0, lab.arg_num("record-fps"));
  const int track = static_cast<int>(lab.arg_num("track"));
  const double from = lab.arg_num("from"), span = std::max(0.1, lab.arg_num("seconds"));
  std::vector<uint8_t> bytes;
  if (file.empty()) {
    bytes = cl::write_multiview_match(walk(rec_fps, 6));
  } else {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
      lab.fail("se-demo-smooth: " + file + " does not open", "next: pass --file=<a demo's path>");
      return;
    }
    bytes.assign(std::istreambuf_iterator<char>(in), {});
  }
  const std::vector<std::pair<std::string, std::string>> in = {
      {"file", file.empty() ? "(a walk written in code)" : file},
      {"fps", to_fixed(fps, 0)},
      {"speed", to_fixed(speed, 2)},
      {"track", std::to_string(track)}};

  Play raw, straight, smooth;
  std::string error;
  if (!play(bytes, track, 0, fps, speed, raw, error) ||
      !play(bytes, track, 1, fps, speed, straight, error) ||
      !play(bytes, track, 2, fps, speed, smooth, error)) {
    lab.fail("se-demo-smooth: " + error, "next: check the file with the se-demo lab");
    return;
  }
  const Numbers a = numbers(raw), b = numbers(smooth), line = numbers(straight);
  gl::LabTable t{"the view's eye per picture at " + to_fixed(fps, 0) + " pictures a second",
                 {"drawn", "pictures", "mean step u", "spread u", "judder u", "worst tick u",
                  "repeats", "between"},
                 {}};
  const auto row = [&](const char* name, const Play& p, const Numbers& n) {
    t.rows.push_back(
        {name, std::to_string(p.step.size()), to_fixed(n.mean, 2), to_fixed(n.spread, 2),
         to_fixed(n.judder, 2), to_fixed(n.tick, 2), to_fixed(n.repeats * 100, 1) + "%",
         to_fixed(p.step.empty()
                      ? 0.0
                      : 100.0 * static_cast<double>(p.between) / static_cast<double>(p.step.size()),
                  1) +
             "%"});
  };
  row("each frame as read (demo_lerp 0)", raw, a);
  row("straight between frames (demo_lerp 1)", straight, line);
  row("the speed carried on (demo_lerp 2)", smooth, b);
  lab.table(t);
  // The others: every player and entity but the view's own, and the view's turn.
  gl::LabTable o{"the other players and things per picture, and the view's turn",
                 {"drawn", "moving pictures", "mean step u", "judder u", "worst tick u", "repeats",
                  "turn judder deg", "worst turn tick deg"},
                 {}};
  const auto others = [&](const char* name, const char* key, Play& p) {
    const double tick = most(p.others_ticks), turn_tick = most(p.turn_ticks);
    const double n = static_cast<double>(std::max<int64_t>(p.others, 1));
    const double turns = static_cast<double>(std::max<int64_t>(p.turns, 1));
    o.rows.push_back({name, std::to_string(p.others), to_fixed(p.others_step / n, 2),
                      to_fixed(p.others_judder / n, 2), to_fixed(tick, 2),
                      to_fixed(100.0 * static_cast<double>(p.others_repeats) / n, 1) + "%",
                      to_fixed(p.turn_judder / turns, 3), to_fixed(turn_tick, 3)});
    lab.metric(std::string(key) + ".others-worst-tick", tick, "u");
    lab.metric(std::string(key) + ".worst-turn-tick", turn_tick, "deg");
    lab.metric(std::string(key) + ".others-judder", p.others_judder / n, "u");
    lab.metric(std::string(key) + ".others-repeats", static_cast<double>(p.others_repeats) / n,
               "share");
    lab.metric(std::string(key) + ".turn-judder", p.turn_judder / turns, "deg");
  };
  others("each frame as read (demo_lerp 0)", "raw", raw);
  others("straight between frames (demo_lerp 1)", "straight", straight);
  others("the speed carried on (demo_lerp 2)", "smooth", smooth);
  lab.table(o);
  // The other players alone: what a shot's or a nail's start does not hide.
  gl::LabTable pl{"the other players alone per picture",
                  {"drawn", "moving pictures", "mean step u", "judder u", "worst tick u"},
                  {}};
  const auto players = [&](const char* name, const char* key, Play& p) {
    const double tick = most(p.players_ticks);
    const double n = static_cast<double>(std::max<int64_t>(p.players, 1));
    pl.rows.push_back({name, std::to_string(p.players), to_fixed(p.players_step / n, 2),
                       to_fixed(p.players_judder / n, 2), to_fixed(tick, 2)});
    lab.metric(std::string(key) + ".players-judder", p.players_judder / n, "u");
    lab.metric(std::string(key) + ".players-worst-tick", tick, "u");
  };
  players("each frame as read (demo_lerp 0)", "raw", raw);
  players("straight between frames (demo_lerp 1)", "straight", straight);
  players("the speed carried on (demo_lerp 2)", "smooth", smooth);
  lab.table(pl);
  for (const auto& [name, n] :
       {std::pair{"raw", a}, std::pair{"straight", line}, std::pair{"smooth", b}}) {
    lab.metric(std::string(name) + ".mean-step", n.mean, "u");
    lab.metric(std::string(name) + ".spread", n.spread, "u");
    lab.metric(std::string(name) + ".judder", n.judder, "u");
    lab.metric(std::string(name) + ".worst-tick", n.tick, "u");
    lab.metric(std::string(name) + ".repeats", n.repeats, "share");
  }
  lab.metric("smooth.between", static_cast<double>(smooth.between), "count");
  lab.metric("smooth.snapped", static_cast<double>(smooth.snapped), "count");
  lab.metric("pictures", static_cast<double>(smooth.step.size()), "count");

  // The stretch charted: from `from` s of pictures (the middle when negative), `span` long.
  const double end = raw.clock.empty() ? 0 : raw.clock.back();
  const double t0 = from >= 0 ? from : std::max(0.0, end / 2 - span / 2);
  const auto cut = [&](const Play& p, const std::vector<double>& v, const std::string& label) {
    gl::Trace tr{label, {}, {}};
    for (size_t i = 0; i < p.clock.size(); i++)
      if (p.clock[i] >= t0 && p.clock[i] <= t0 + span) {
        tr.x.push_back(p.clock[i]);
        tr.y.push_back(v[i]);
      }
    return tr;
  };
  gl::LineChart steps;
  steps.spikes = false;
  steps.points = true;
  steps.frame = {"HOW FAR THE VIEW MOVED EACH PICTURE",
                 (file.empty() ? std::string("a steady 320 u/s walk recorded at ") +
                                     to_fixed(rec_fps, 0) + " frames a second"
                               : file) +
                     ", drawn at " + to_fixed(fps, 0) + " pictures a second",
                 "t (s)",
                 "eye step on the plan (units)",
                 960,
                 420};
  steps.traces = {cut(raw, raw.step, "each frame as read"),
                  cut(straight, straight.step, "straight between frames"),
                  cut(smooth, smooth.step, "the speed carried on")};
  const gl::Chart c = gl::line_chart(steps);
  lab.shot(
      {"steps", c.title,
       "The distance the view's eye moved on the plan from one picture to the next. Read as is, "
       "a picture shows the newest frame: some pictures repeat the last (0) and the next "
       "jumps two frames; drawn between the last two frames, each picture moves by the time "
       "that passed.",
       "between frames, the dots lie on one band at the walk's speed over the picture rate; "
       "as read, they split between 0, one frame's step and two",
       in},
      gl::to_picture(c.plot));
  gl::LineChart xs;
  xs.spikes = false;
  xs.points = true;
  xs.frame = {"THE VIEW'S EYE ALONG X", steps.frame.subtitle, "t (s)", "eye x (units)", 960, 420};
  const double xspan = std::min(span, 0.25);
  const auto cut_x = [&](const Play& p, const std::string& label) {
    gl::Trace tr{label, {}, {}};
    for (size_t i = 0; i < p.clock.size(); i++)
      if (p.clock[i] >= t0 && p.clock[i] <= t0 + xspan) {
        tr.x.push_back(p.clock[i]);
        tr.y.push_back(p.x[i]);
      }
    return tr;
  };
  xs.traces = {cut_x(raw, "each frame as read"), cut_x(straight, "straight between frames"),
               cut_x(smooth, "the speed carried on")};
  const gl::Chart cx = gl::line_chart(xs);
  lab.shot(
      {"eye-x", cx.title,
       "The eye's x picture by picture over a quarter of a second: as read it holds, then jumps "
       "when a frame arrives; between frames it runs on a line through the frames' places, a "
       "frame behind.",
       "as read, pairs of dots at one height (a repeat) or a wide gap; between frames, evenly "
       "spaced",
       in},
      gl::to_picture(cx.plot));
  if (b.judder > a.judder + 1e-9)
    lab.fail("se-demo-smooth: drawn between frames juddered more (" + to_fixed(b.judder, 2) +
                 " u) than as read (" + to_fixed(a.judder, 2) + " u)",
             "next: read client/demos/demo_lerp.cpp's lerp_at; skill: shooter");
}

const gl::LabSpec kSpec{
    "se-demo-smooth",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/client: a demo drawn between its frames (demo_lerp.hpp) in the paced "
    "playback (timedemo.hpp)",
    "shooter",
    "Does a played demo move smoothly at a display's picture rate, and by how much more than "
    "drawing each frame as read?",
    {
        {"file", "",
         "a demo's path (plain, packed or in an archive); empty: a walk written in code"},
        {"track", "-1",
         "the slot the view rides in a multiview recording (-1: the lowest playing)"},
        {"fps", "60", "pictures a second the demo is drawn at"},
        {"speed", "1", "how fast the demo plays (demo_speed): 0.25 slow motion, 4 fast"},
        {"record-fps", "77", "the written walk's frames a second (a modern server's default)"},
        {"from", "-1", "where the charts start, s of play (-1: the middle)"},
        {"seconds", "2", "how long the charts run, s"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
