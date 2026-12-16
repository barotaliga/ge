// LAB `camera-breath`: the breathing head (engine/camera/breath.hpp) through a scripted minute:
// standing 20 s, running at 8 m/s for 30 s, standing again for 100 s, at 60 Hz. Charts: the
// effort, the breaths a minute and the heart over the run; the eye's lift and tip, breath by
// breath. Measured: breaths a minute at rest, at the end of the run and a minute after; the
// largest lift and tip at rest and after the run. Fails a rest breath outside 12..16 a minute,
// a gasp that lifts the eye less than five rest breaths, an effort still over half a minute
// after the run, or one that never comes down.
//
// ge:summary Lab: the breathing head over rest, a run and the recovery: effort, rate, lift, tip
// ge:keywords lab camera breath breathing effort recovery gasp heart-rate v_breath panting
// ge:skill camera labs
// ge:test tests/camera_breath_test.cpp
#include <cmath>
#include <string>
#include <vector>

#include "camera/breath.hpp"
#include "camera_sketch.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/plot.hpp"

namespace {

namespace gl = ge::lab;
namespace cam = ge::camera;
namespace sk = ge::lab::camera_sketch;

constexpr double kHz = 60, kRunFrom = 20, kRunTo = 50, kEnd = 150;
constexpr double kDeg = 180 / 3.141592653589793;

void run(gl::Lab& lab) {
  const cam::BreathRow row;
  cam::BreathState st;
  std::vector<double> t, effort, rate, heart, lift_mm, tip_deg;
  std::vector<double> starts;  // each breath's start, s
  double rest_lift = 0, gasp_lift = 0, gasp_tip = 0;
  const int frames = static_cast<int>(kEnd * kHz);
  for (auto* v : {&t, &effort, &rate, &heart, &lift_mm, &tip_deg})
    v->reserve(static_cast<size_t>(frames));
  for (int f = 1; f <= frames; ++f) {
    const double now = f / kHz;
    const bool running = now >= kRunFrom && now < kRunTo;
    const double was = st.phase;
    cam::step_breath(row, st, running ? 8 : 0, true, false, 1 / kHz);
    if (st.phase < was) starts.push_back(now);
    const cam::BreathOffset o = cam::breath_offset(row, st, 1);
    t.push_back(now);
    effort.push_back(st.effort);
    heart.push_back(st.heart_bpm);
    lift_mm.push_back(o.up * 1000);
    tip_deg.push_back(o.tip * kDeg);
    if (now < kRunFrom) rest_lift = std::fmax(rest_lift, o.up);
    if (now >= kRunTo && now < kRunTo + 10) {
      gasp_lift = std::fmax(gasp_lift, o.up);
      gasp_tip = std::fmax(gasp_tip, o.tip);
    }
  }
  // Breaths a minute at a moment: the rate the effort sets (each breath keeps it as it runs).
  auto rate_at = [&](double at) {
    const double e = effort[static_cast<size_t>(at * kHz) - 1];
    return row.rate_rest + (row.rate_most - row.rate_rest) * e;
  };
  for (const double now : t) rate.push_back(rate_at(now));
  const double at_rest = rate_at(kRunFrom - 1), at_end = rate_at(kRunTo),
               after = rate_at(kRunTo + 60);
  lab.metric("breaths-begun", static_cast<double>(starts.size()), "count");
  const double effort_end = effort[static_cast<size_t>(kRunTo * kHz) - 1];
  const double effort_after = effort[static_cast<size_t>((kRunTo + 60) * kHz) - 1];
  lab.metric("rest.breaths-a-minute", at_rest, "1/min");
  lab.metric("run.breaths-a-minute", at_end, "1/min");
  lab.metric("after-60s.breaths-a-minute", after, "1/min");
  lab.metric("run.effort", effort_end, "share");
  lab.metric("after-60s.effort", effort_after, "share");
  lab.metric("rest.lift", rest_lift * 1000, "mm");
  lab.metric("gasp.lift", gasp_lift * 1000, "mm");
  lab.metric("gasp.tip", gasp_tip * kDeg, "deg");

  gl::LineChart body;
  body.frame = {"EFFORT, BREATHS AND HEART", "standing, running at 8 m/s from 20 to 50 s, standing",
                "t (s)", "share; breaths and beats a minute / 200"};
  body.spikes = false;
  std::vector<double> rate_s, heart_s;
  rate_s.reserve(t.size());
  heart_s.reserve(t.size());
  for (size_t k = 0; k < t.size(); ++k) {
    rate_s.push_back(rate[k] / 200);
    heart_s.push_back(heart[k] / 200);
  }
  body.traces.push_back({"effort", t, effort});
  body.traces.push_back({"breaths/min / 200", t, rate_s});
  body.traces.push_back({"heart/min / 200", t, heart_s});
  const gl::Chart c1 = gl::line_chart(body);
  lab.shot({"effort",
            c1.title,
            "The effort climbs through the run, the breaths and the heart with it; after it the "
            "effort falls quickly for half a minute, then slowly.",
            "a rising curve from 20 to 50 s, then a fast drop easing into a long tail; the "
            "breath rate stepping up and back down with it",
            {}},
           gl::to_picture(c1.plot));

  gl::LineChart head;
  head.frame = {"THE EYE ON EACH BREATH", "lift (mm) and tip back (deg x 10)", "t (s)", ""};
  head.spikes = false;
  std::vector<double> tip10;
  tip10.reserve(tip_deg.size());
  for (const double d : tip_deg) tip10.push_back(d * 10);
  head.traces.push_back({"lift mm", t, lift_mm});
  head.traces.push_back({"tip deg x 10", t, tip10});
  const gl::Chart c2 = gl::line_chart(head);
  lab.shot(
      {"head",
       c2.title,
       "The eye's rise and tip back on every breath: a millimetre at rest, nearly a centimetre "
       "on the gasps after the run.",
       "slow small humps before 20 s; fast, tall ones from the end of the run, shrinking and "
       "slowing over the next minute",
       {}},
      gl::to_picture(c2.plot));

  if (at_rest < 12 || at_rest > 16) {
    lab.fail("at rest the head breathes " + sk::num(at_rest, 0) + " times a minute",
             "rate_rest in BreathRow and step_breath's phase (skill: camera).");
  }
  if (gasp_lift < 5 * rest_lift) {
    lab.fail("a gasp lifts the eye " + sk::num(gasp_lift * 1000, 1) +
                 " mm, under five rest "
                 "breaths' " +
                 sk::num(rest_lift * 1000, 1),
             "breath_offset's depth and gasp gain in engine/camera/breath.cpp (skill: camera).");
  }
  if (effort_after > 0.5 * effort_end || effort_after <= 0) {
    lab.fail("a minute after the run the effort is " + sk::num(effort_after, 2) + " of " +
                 sk::num(effort_end, 2),
             "the two-part fall in step_breath (skill: camera).");
  }
}

const gl::LabSpec kSpec{
    "camera-breath",
    gl::LabKind::scenario,
    "engine",
    "engine/camera/breath.hpp (the effort, the breath's rate, depth and shape, the eye's move)",
    "camera",
    "Does the head breathe slowly and barely at rest, heave after a run and calm over a minute?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
