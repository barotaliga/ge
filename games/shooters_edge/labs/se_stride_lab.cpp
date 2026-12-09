// LAB `se-stride`: HOW THE STRIDE VIEW WALKS AGAINST A GAME'S OWN BOB (classic/stride_view.hpp).
// One player runs a script at 60 frames a second: stand 0.3 s, run forward at 320 units a second
// for 1.2 s, jump and fly 0.5 s, run on 0.8 s, strafe right 0.8 s, stand. Each frame the classic
// first-person rig's own bob and strafe roll (engine/camera's `classic_first_person`, what Quake
// and QuakeWorld draw by default) and the stride view (`v_stride 1`: Quake III Arena's walk,
// its clock run here by `StrideClock`) are worked out for the same motion, and the eye's lift,
// the pitch and the roll of each are charted against time, the script's phases shaded. With
// `--crouched` the stride is worked out crouched (its pitch and roll three times as much).
//
// What to look for: the stride's lift rising twice a stride (once a foot) where the classic bob
// rises once a cycle; the stride's pitch nodding with each step and tipping down while running
// forward; its roll rocking to each foot and leaning into the strafe; both flat while flying
// (the stride's clock waits, the classic bob is held) and still when standing.
//
// ge:summary Lab: the stride view's lift, pitch and roll against the classic bob over a run
// ge:keywords lab se-stride stride-view view-bob run-tilt classic-bob v_stride chart
// ge:skill classic labs
// ge:test tests/classic_stride_view_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "arena_chart.hpp"
#include "brush/map.hpp"
#include "camera/first_person.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/stride_view.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace gc = ge::classic;
namespace la = shooters_edge::labs;
using ge::core::num::to_fixed;

constexpr double kDt = 1.0 / 60;
constexpr double kRadToDeg = 57.29577951308232;

// The script's phases: from, to, what, velocity (units/s), on the ground.
struct Phase {
  double from, to;
  const char* what;
  sh::Vec3f velocity;
  bool ground;
};
constexpr Phase kScript[] = {
    {0.0, 0.3, "stand", {0, 0, 0}, true},     {0.3, 1.5, "run", {320, 0, 0}, true},
    {1.5, 2.0, "fly", {320, 0, 0}, false},    {2.0, 2.8, "run", {320, 0, 0}, true},
    {2.8, 3.6, "strafe", {0, -320, 0}, true}, {3.6, 4.0, "stand", {0, 0, 0}, true},
};

void run(gl::Lab& lab) {
  const bool crouched = lab.arg("crouched") == "1";
  const ge::camera::FirstPersonRow row = ge::camera::classic_first_person(ge::brush::kUnitM);
  gc::StrideClock clock;
  const gc::StrideFeel feel;
  gl::Trace own_lift{"the game's own bob", {}, {}}, stride_lift{"the stride view", {}, {}};
  gl::Trace own_roll{"the game's own roll", {}, {}}, stride_roll{"the stride view", {}, {}};
  gl::Trace stride_pitch{"the stride view", {}, {}}, own_pitch{"the game's own", {}, {}};
  double own_clock = 0, held = 0, most_lift = 0, most_roll = 0, most_pitch = 0;
  int foot_falls = 0, last_foot = 0;
  const double end = kScript[std::size(kScript) - 1].to;
  for (int i = 0; static_cast<double>(i) * kDt < end; i++) {
    const double t = static_cast<double>(i) * kDt;
    const Phase* p = &kScript[0];
    for (const Phase& ph : kScript)
      if (t >= ph.from && t < ph.to) p = &ph;
    const float speed = sh::length({p->velocity.x, p->velocity.y, 0});
    // The game's own: the classic bob on its clock (held in the air), the strafe's roll.
    double lift = held;
    if (p->ground) {
      own_clock += kDt;
      lift = ge::camera::first_person_bob(row, own_clock, speed * ge::brush::kUnitM) /
             ge::brush::kUnitM;
      held = lift;
    }
    const double roll =
        ge::camera::strafe_roll(row, -p->velocity.y * ge::brush::kUnitM) * kRadToDeg;
    // The stride view.
    clock.step(kDt * 1000, speed, p->ground, crouched, false);
    gc::StrideIn in;
    in.velocity = p->velocity;
    in.cycle = clock.cycle();
    in.crouched = crouched;
    const gc::StrideMotion m = gc::stride_motion(in, feel);
    const int foot = (clock.cycle() & 128) != 0 ? 1 : 0;
    if (foot != last_foot) foot_falls++;
    last_foot = foot;
    for (auto [tr, v] :
         {std::pair{&own_lift, lift}, std::pair{&stride_lift, double(m.lift)},
          std::pair{&own_roll, roll}, std::pair{&stride_roll, double(m.angles.z)},
          std::pair{&stride_pitch, double(m.angles.x)}, std::pair{&own_pitch, 0.0}}) {
      tr->x.push_back(t);
      tr->y.push_back(v);
    }
    most_lift = std::max(most_lift, double(m.lift));
    most_roll = std::max(most_roll, std::abs(double(m.angles.z)));
    most_pitch = std::max(most_pitch, std::abs(double(m.angles.x)));
  }
  lab.metric("stride.lift_most_units", most_lift, "units");
  lab.metric("stride.roll_most_deg", most_roll, "degrees");
  lab.metric("stride.pitch_most_deg", most_pitch, "degrees");
  lab.metric("stride.foot_changes", foot_falls, "steps");
  const std::string sub =
      std::string("320 units a second, 60 frames a second") + (crouched ? ", crouched" : "");
  const auto chart = [&](const char* title, const char* y, gl::Trace a, gl::Trace b) {
    gl::LineChart c;
    c.frame = {title, sub, "t (s)", y};
    c.spikes = false;
    c.traces = {std::move(a), std::move(b)};
    for (const Phase& ph : kScript)
      if (std::string(ph.what) != "stand") c.bands.push_back({ph.from, ph.to, ph.what});
    return gl::line_chart(c);
  };
  const std::vector<std::pair<std::string, std::string>> in = {{"crouched", lab.arg("crouched")}};
  la::shoot(lab, "lift",
            chart("THE EYE'S LIFT", "units", std::move(own_lift), std::move(stride_lift)),
            "The eye raised over its height by the game's own bob and by the stride view.",
            "the stride rising once a foot, flat while flying and standing", in);
  la::shoot(lab, "pitch",
            chart("THE VIEW'S PITCH", "degrees, down positive", std::move(own_pitch),
                  std::move(stride_pitch)),
            "The view tipped by the stride view: a nod each step and a lean down running forward; "
            "the game's own bob tips nothing.",
            "a nod each step on top of a steady lean while running forward", in);
  la::shoot(lab, "roll",
            chart("THE VIEW'S ROLL", "degrees, right side down positive", std::move(own_roll),
                  std::move(stride_roll)),
            "The view rolled by the game's own strafe roll and by the stride view.",
            "the stride rocking to each foot, and both leaning into the strafe", in);
}

const gl::LabSpec kSpec{
    "se-stride",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/classic/stride_view (the walking view any classic game can draw)",
    "classic",
    "Does the stride view lift, nod and rock with each step and lean into a run, against the "
    "game's own bob, and wait in the air?",
    {
        {"crouched", "0", "1: the stride worked out crouched"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
