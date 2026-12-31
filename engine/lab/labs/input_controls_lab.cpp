// LAB `input-controls`: a player's controls recorded and played back
// (engine/input/controls_tape.hpp) on a mover whose step is as long as the frame, so another split
// of the same time is another path. Six seconds are recorded at an uneven rate with one picture
// that froze, half a second long, as the first shot is fired; the recording goes through its text
// and is played at each pace: frame by frame (this machine drawing faster, then slower, than the
// recording), without waiting, and by the wall clock. The first three must end where the recorded
// player did; the last strays, and the player's own measure of it (`drift`) must say so.
//
// ge:summary Lab: recorded controls played back at every pace, how far each strays from the path
// ge:keywords lab input controls-recording controls-tape play-back pace drift path freeze
// ge:keywords reproduce-bug frame-times
// ge:skill input labs
// ge:test tests/input_controls_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "input/controls_tape.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"

namespace {

namespace gl = ge::lab;
namespace in = ge::input;

constexpr uint16_t kForward = 26, kLeft = 4, kRight = 7;
constexpr double kDegree = 0.017453292519943295;

struct Mover {
  in::InputState s;
  double yaw = 0, vx = 0, vy = 0, x = 0, y = 0;
  int shots = 0;

  // Friction, then a push toward where the keys point: the order that makes a frame's length count.
  // No step is longer than a tenth of a second, as in the games.
  void step(double took, const in::Queue& q) {
    const double dt = std::min(took, 0.1);
    in::update(s, q);
    yaw -= static_cast<double>(s.mouse.dx) * 0.066;
    const double keep = std::max(0.0, 1 - 6 * dt);
    vx *= keep;
    vy *= keep;
    const double f = s.keys_held[kForward] ? 1 : 0;
    const double r = (s.keys_held[kRight] ? 1 : 0) - (s.keys_held[kLeft] ? 1 : 0);
    // The turn as a rational rotation of small steps, the same on every machine.
    const double a = yaw * kDegree / 32;
    double c = (1 - a * a / 4) / (1 + a * a / 4), n = a / (1 + a * a / 4);
    for (int i = 0; i < 5; i++) {
      const double c2 = c * c - n * n;
      n = 2 * c * n;
      c = c2;
    }
    vx += (c * f + n * r) * 2000 * dt;
    vy += (n * f - c * r) * 2000 * dt;
    x += vx * dt;
    y += vy * dt;
    shots += s.mouse.buttons.pressed & 1u;
  }
  in::ControlsPlace place() const { return {{x, y, 0}, {0, yaw, 0}, {vx, vy, 0}}; }
};

struct Path {
  Mover end;
  gl::Trace trace;
  in::ControlsDrift drift;
};

Path play(const in::ControlsFile& file, const char* name, in::ControlsPace pace,
          uint64_t frame_ns) {
  Path out;
  out.trace.label = name;
  in::ControlsPlayer p;
  in::Queue q;
  in::WindowMoment window;
  uint64_t wall = 0, clock = 0;
  p.begin(file, pace, {}, clock, wall);
  while (!p.done()) {
    wall = std::max(wall + frame_ns, p.due_ns());
    const in::ControlsPlace at = out.end.place();
    const uint64_t now = p.frame(wall, q, window, &at);
    out.end.step(static_cast<double>(now - clock) * 1e-9, q);
    clock = now;
    out.trace.x.push_back(out.end.x);
    out.trace.y.push_back(out.end.y);
  }
  out.drift = p.drift();
  return out;
}

void run(gl::Lab& lab) {
  Mover player;
  gl::Trace walked{"the player", {}, {}};
  in::ControlsStart start;
  start.set_fact("map", "a floor");
  start.binds = {
      {"game", "w", "+forward"}, {"game", "a", "+moveleft"}, {"game", "d", "+moveright"}};
  start.place = player.place();
  in::ControlsRecorder rec;
  rec.begin(start, player.s, 0);
  uint64_t now = 0;
  for (int i = 0; i < 800; i++) {
    const bool froze = i == 400;
    const uint64_t dt =
        froze ? 500'000'000 : 5'500'000 + static_cast<uint64_t>(i * 7919 % 13) * 250'000;
    now += dt;
    in::Queue q;
    q.read_ns = now;
    const auto key = [&](uint16_t k, bool down) {
      q.push(in::key_event(now - 1'000'000, 1, k, down));
    };
    if (i == 5) key(kForward, true);
    if (i % 160 == 40) key(kRight, true);
    if (i % 160 == 100) key(kRight, false);
    if (i % 160 == 110) key(kLeft, true);
    if (i % 160 == 159) key(kLeft, false);
    const int turn = i % 200 < 100 ? 7 : -9;
    q.push(in::motion_event(now, 2, static_cast<float>(turn), 1, 0, 0, true));
    if (froze) q.push(in::button_event(now, 2, in::EventType::mouse_button, 0, true));
    if (i == 420) q.push(in::button_event(now, 2, in::EventType::mouse_button, 0, false));
    const in::ControlsPlace at = player.place();
    rec.frame(now, q, {}, &at);
    player.step(static_cast<double>(dt) * 1e-9, q);
    walked.x.push_back(player.x);
    walked.y.push_back(player.y);
  }
  rec.end();
  const std::string text = rec.take();
  lab.attach("run.controls", std::vector<uint8_t>(text.begin(), text.end()));
  in::ControlsFile file;
  std::string error;
  if (!in::read_controls(text, file, error)) {
    lab.fail(
        "the recording does not read back: " + error,
        "Run tests/input_controls_test and read engine/input/controls_file.cpp (skill: input).");
    return;
  }
  const in::ControlsSummary sum = in::summarize(file);
  lab.metric("recording.seconds", sum.seconds, "s");
  lab.metric("recording.bytes-a-second", static_cast<double>(text.size()) / sum.seconds, "B");
  lab.metric("recording.longest", sum.longest * 1000, "ms");

  const Path paths[] = {
      play(file, "frames, a faster machine", in::ControlsPace::frames, 2'000'000),
      play(file, "frames, a slower machine", in::ControlsPace::frames, 33'000'000),
      play(file, "fast", in::ControlsPace::fast, 1),
      play(file, "clock at 60 fps", in::ControlsPace::clock, 16'666'667)};
  gl::LabTable table{
      "how far each play-back strays", {"pace", "at the end", "the worst", "left at"}, {}};
  const auto fixed = [](double v) {
    char b[24];
    std::snprintf(b, sizeof b, "%.3f", v);
    return std::string(b);
  };
  for (const Path& p : paths) {
    const double off = in::apart(p.end.place(), player.place());
    table.rows.push_back({p.trace.label, fixed(off), fixed(p.drift.worst),
                          p.drift.left_at < 0 ? "never" : fixed(p.drift.left_at) + " s"});
    const bool by_clock = &p == &paths[3];
    if (p.end.shots != player.shots || (!by_clock && off > 1e-6) ||
        (by_clock && p.drift.left_at < 0))
      lab.fail(std::string("played back by ") + p.trace.label + ", the player ended " + fixed(off) +
                   " units off",
               "Run tests/input_controls_test (skill: input); the tape is "
               "engine/input/controls_tape.cpp.");
  }
  lab.table(table);
  lab.metric("clock.worst", paths[3].drift.worst, "units");

  gl::LineChart chart;
  chart.frame = {"RECORDED CONTROLS PLAYED BACK", "the path from above", "x (units)", "y (units)"};
  chart.spikes = false;
  chart.traces = {walked, paths[0].trace, paths[3].trace};
  const gl::Chart drawn = gl::line_chart(chart);
  lab.shot({"paths",
            drawn.title,
            "The recorded player's path, the same controls played back frame by frame, and by the "
            "wall clock at 60 pictures a second.",
            "the play-back frame by frame lies on the player's path to the end; the one by the "
            "clock leaves it for good at the picture that froze",
            {}},
           gl::to_picture(drawn.plot));
}

const gl::LabSpec kSpec{
    "input-controls",
    gl::LabKind::scenario,
    "engine",
    "engine/input/",
    "input",
    "Do a player's recorded controls take the player down the same path when they are played back, "
    "on a faster and a slower machine, and does a play-back that strays say so?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
