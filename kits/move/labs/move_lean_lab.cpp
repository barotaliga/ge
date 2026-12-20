// LAB `move-lean`: leaning round a corner (kits/move/lean.hpp). Two charts off the real step: the
// lean over a press and a release for the slow and the quick tuning, in the open and beside a wall
// (the wall's cut holds the eye short of it); and the lean reached against the wall's distance to
// the right of the eye, level and with the dip (the dipped trace meets a shelf just under the
// lean box that the level one clears). Every number comes off `step_move`, so the digest holds the
// model.
//
// ge:summary Lab: the lean over a press and release, and the lean a wall or a shelf allows
// ge:keywords lab move lean leaning peek corner wall-cut dip chart lean_step
// ge:skill move labs
// ge:test tests/move_lean_test.cpp
#include <cmath>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "move/box_world.hpp"
#include "move/knobs.hpp"
#include "move/lean.hpp"

namespace {

namespace gl = ge::lab;
namespace mv = ge::move;
using ge::core::num::to_fixed;

constexpr double kHz = 100;  // 10 ms steps, the times whole numbers of steps

// The two tunings the lab draws: the slower and the quicker of the classic pair.
mv::MoveSpec tuned(bool quick, const std::string& set, gl::Lab& lab) {
  mv::MoveSpec spec = mv::classic_arena();
  spec.lean_limit = 28;
  spec.lean_grow_time = quick ? 0.2 : 0.28;
  spec.lean_back_time = quick ? 0.3 : 0.35;
  spec.lean_box_half = quick ? 8 : 12;
  spec.lean_box_low = quick ? -7 : -6;
  spec.lean_box_high = quick ? 4 : 10;
  std::string error;
  if (!mv::apply_knobs(spec, set, error)) lab.fail(error, "fix --set and run again");
  return spec;
}

// A floor, and a wall whose face is `wall` units to the right of the eye (none when 0); `shelf`
// makes it a ledge whose top is a unit under the lean box's bottom (a level lean clears it).
mv::BoxWorld room(double wall, bool shelf, const mv::MoveSpec& spec) {
  const double top = mv::eye_height(spec, 0) + spec.lean_box_low - 1;
  mv::BoxWorld w;
  mv::add_box(w, {-1000, -10, -1000}, {1000, 0, 1000});
  if (wall > 0) mv::add_box(w, {wall, 0, -200}, {wall + 40, shelf ? top : 200, 200});
  return w;
}

// The lean held right for `press` seconds, then let go, over `seconds`.
gl::Trace press_and_release(const mv::MoveSpec& spec, const mv::World& world, double press,
                            double seconds, const std::string& label) {
  gl::Trace t{label, {}, {}};
  mv::MoveState s = mv::stand_at(spec, world, {0, 0, 0});
  const auto steps = static_cast<int>(std::lround(seconds * kHz));
  for (int i = 0; i < steps; ++i) {
    mv::MoveCmd cmd;
    cmd.lean = s.t < press ? 1 : 0;
    mv::step_move(spec, world, s, cmd, 1 / kHz);
    t.x.push_back(s.t);
    t.y.push_back(s.lean);
  }
  return t;
}

double lean_reached(const mv::MoveSpec& spec, const mv::World& world) {
  mv::MoveState s = mv::stand_at(spec, world, {0, 0, 0});
  mv::MoveCmd cmd;
  cmd.lean = 1;
  for (int i = 0; i < 100; ++i) mv::step_move(spec, world, s, cmd, 1 / kHz);
  return s.lean;
}

void shoot(gl::Lab& lab, const std::string& id, const gl::Chart& chart, const std::string& caption,
           const std::string& look_for) {
  const std::string svg = gl::to_svg(chart.plot);
  lab.attach(id + ".svg", std::vector<uint8_t>(svg.begin(), svg.end()));
  lab.shot({id, chart.title, caption, look_for, {{"set", lab.arg("set")}}},
           gl::to_picture(chart.plot));
  lab.note(gl::chart_text(chart, 0));
}

void run(gl::Lab& lab) {
  const std::string& set = lab.arg("set");
  const double press = lab.arg_num("press");

  // 1. The lean over a press and a release.
  gl::LineChart over;
  over.frame = {"THE LEAN OVER A PRESS AND A RELEASE",
                "the right key held " + to_fixed(press, 2) + " s, then let go", "t (s)",
                "lean (units, right positive)"};
  over.spikes = false;
  over.rules = {28};
  over.marks.push_back({press, "let go"});
  for (const bool quick : {false, true}) {
    const mv::MoveSpec spec = tuned(quick, set, lab);
    const char* name = quick ? "quick" : "slow";
    for (const double wall : {0.0, 20.0}) {
      const mv::BoxWorld w = room(wall, false, spec);
      const mv::World world = mv::as_world(w);
      const std::string label = std::string(name) + (wall > 0 ? ", wall 20 right" : ", open");
      const gl::Trace t = press_and_release(spec, world, press, press + 0.6, label);
      double top = 0, at_limit = -1, upright = -1;
      for (size_t i = 0; i < t.y.size(); ++i) {
        if (t.y[i] > top) top = t.y[i];
        if (at_limit < 0 && t.y[i] >= spec.lean_limit) at_limit = t.x[i];
        if (upright < 0 && t.x[i] > press && t.y[i] == 0) upright = t.x[i] - press;
      }
      const std::string key = std::string(name) + (wall > 0 ? ".wall" : ".open");
      lab.metric(key + ".top", top, "L");
      if (wall == 0) lab.metric(key + ".to-limit", at_limit, "s");
      lab.metric(key + ".back-to-upright", upright, "s");
      over.traces.push_back(t);
    }
  }
  shoot(lab, "over-time", gl::line_chart(over),
        "The lean while the right key is held and after it is let go, for the slower and the "
        "quicker tuning, in the open and with a wall 20 units to the right of the eye. The dashed "
        "line is the limit.",
        "straight ramps (a constant speed, no easing) up to the limit and back down to zero; the "
        "quick tuning reaches the limit sooner and returns sooner; beside the wall each line stops "
        "where the swept box meets it (the wider box stops shorter) and returns from there");

  // 2. The lean reached against the wall's distance, level and dipped.
  gl::LineChart reach;
  reach.frame = {"THE LEAN A WALL OR A SHELF ALLOWS",
                 "the slow tuning held right for a second; the wall's face this far right",
                 "wall's distance (units)", "lean reached (units)"};
  reach.spikes = false;
  reach.points = true;
  reach.rules = {28};
  struct Row {
    const char* label;
    bool shelf;
    double dip;
  };
  for (const Row& row : {Row{"wall", false, 0}, Row{"shelf, level", true, 0},
                         Row{"shelf, dipped 0.25", true, 0.25}}) {
    mv::MoveSpec spec = tuned(false, set, lab);
    spec.lean_dip = row.dip;
    gl::Trace t{row.label, {}, {}};
    for (int step = 0; step <= 8; ++step) {
      const double d = 16 + 4 * step;
      const mv::BoxWorld w = room(d, row.shelf, spec);
      const mv::World world = mv::as_world(w);
      t.x.push_back(d);
      t.y.push_back(lean_reached(spec, world));
    }
    lab.metric(std::string(row.label) + ".at-24", t.y[2], "L");
    reach.traces.push_back(t);
  }
  shoot(lab, "reach", gl::line_chart(reach),
        "How far the slow tuning leans with a wall, or a shelf a unit under the lean box, at each "
        "distance to the right of the eye: level, and with the trace dipped a quarter unit down "
        "per unit sideways.",
        "the wall's line rises one for one (the distance less the box's half width) until the "
        "limit; the level trace clears the shelf at every distance; the dipped trace meets it and "
        "is cut like the wall (its points cover the wall's), until the dip passes under the shelf");
}

const gl::LabSpec kSpec{
    "move-lean",
    gl::LabKind::sim,
    "engine",
    "kits/move/lean.hpp (leaning round a corner)",
    "move",
    "How fast does a lean grow and return, and how far does a wall or a shelf let it go?",
    {
        {"press", "0.5", "seconds the lean key is held in the first chart"},
        {"set", "", "knobs set on both tunings, name=value,... (kits/move/knobs.cpp)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
