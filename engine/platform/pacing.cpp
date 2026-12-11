// The window's frame pacing (pacing.hpp).
//
// ge:summary The pacing cvars, the cap's wait on the clock, framestats
// ge:keywords pacing framestats add_pacing_cvars r_fps
// ge:skill platform
#include "platform/pacing.hpp"

#include <cmath>
#include <cstdlib>
#include <string>

#include "console/console.hpp"
#include "core/num.hpp"
#include "core/num_text.hpp"

namespace ge::platform {

namespace {

// A report of many lines, a console line each.
void print_lines(console::Console& c, const std::string& text) {
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = text.find('\n', at);
    c.print(
        std::string_view(text).substr(at, end == std::string::npos ? std::string::npos : end - at));
    if (end == std::string::npos) break;
    at = end + 1;
  }
}

}  // namespace

void add_pacing_cvars(console::Console& con, Pacing& p) {
  using console::CvarKind;
  using console::kArchive;
  con.cvars().bind({.name = "vid_vsync",
                    .fallback = "1",
                    .flags = kArchive,
                    .help = "Whether a frame is shown at the display's refresh.",
                    .kind = CvarKind::boolean,
                    .values = "0: as soon as drawn, the least lag, tearing where the platform "
                              "allows it; 1: at the refresh, no tearing (the default)"},
                   &p.settings.vsync);
  con.cvars().bind({.name = "cl_maxfps",
                    .fallback = "0",
                    .flags = kArchive,
                    .help = "The most frames a second, held on an even grid.",
                    .kind = CvarKind::number,
                    .min = 0,
                    .max = 10000,
                    .values = "0: no cap (the default); 0..10000: that many"},
                   &p.settings.max_fps);
  con.cvars().bind(
      {.name = "cl_maxfps_hz",
       .fallback = "0",
       .flags = kArchive,
       .help = "The frame cap as a multiple of the display's refresh, which wins over cl_maxfps.",
       .kind = CvarKind::number,
       .min = 0,
       .max = 16,
       .values =
           "0: off (the default); 0..16: that multiple, 1 the refresh, 2 twice it and 0.5 half"},
      &p.settings.hz_mult);
  con.cvars().bind(
      {.name = "vid_framelatency",
       .fallback = "2",
       .flags = kArchive,
       .help = "The frames the GPU may have queued when a frame reads its input.",
       .kind = CvarKind::integer,
       .min = loop::kMinLatency,
       .max = loop::kMaxLatency,
       .values =
           "1: the least lag while CPU and GPU together fit a refresh; 2: no missed refresh until "
           "either alone passes one (the default); 3: the swap chain's third image too",
       .related = "vid_steady"},
      &p.settings.latency);
  con.cvars().bind(
      {.name = "vid_steady",
       .fallback = "1",
       .flags = kArchive,
       .help = "Whether the game moves in whole refreshes at vsync, so motion is even whenever a "
               "frame starts.",
       .kind = CvarKind::boolean,
       .values = "0: by the measured time between frames; 1: in whole refreshes (the default)",
       .related = "vid_framelatency"},
      &p.settings.steady);
  con.cvars().bind({.name = "vid_vsync_lagfix",
                    .fallback = "0",
                    .flags = kArchive,
                    .help = "Whether each frame starts just in time to finish before its refresh "
                            "with vsync, its input that much fresher.",
                    .kind = CvarKind::boolean,
                    .values = "0: frames start as soon as they may (the default); 1: just in time, "
                              "for frames well under a refresh"},
                   &p.settings.late_start);
  con.cvars().bind(
      {.name = "vid_vsync_lagfix_spare",
       .fallback = "1",
       .flags = kArchive,
       .help = "The time vid_vsync_lagfix leaves spare before the refresh, in ms.",
       .kind = CvarKind::number,
       .min = 0,
       .max = 10,
       .values =
           "0..10: that many ms, lower less lag and too low missing refreshes (1 the default)"},
      &p.settings.late_margin_ms);
  con.cvars().bind(
      {.name = "vid_lowlatency",
       .fallback = "0",
       .flags = kArchive,
       .help = "The least lag between your hands and the picture, over the frame settings.",
       .kind = CvarKind::integer,
       .min = 0,
       .max = 2,
       .values = "0: the frame settings as they are (the default); 1: one frame in flight, each "
                 "started just in time for the refresh; 2: that with vsync off and the frame rate "
                 "held just under the refresh, best on a display of variable refresh",
       .related = "vid_framelatency vid_vsync_lagfix vid_vsync"},
      &p.settings.low_latency);
  con.cvars().bind({.name = "scr_showfps",
                    .fallback = "0",
                    .flags = kArchive,
                    .help = "Whether the frame rate is shown in a corner.",
                    .kind = CvarKind::integer,
                    .min = 0,
                    .max = 2,
                    .values = "0: off (the default); 1: the frame rate; 2: with the last frames' "
                              "times as a graph, the refresh's interval a line",
                    .related = "scr_showspeed scr_clock"},
                   &p.show);
  // $r_fps: the frames drawn in the last second (the last frames' mean rate while under one).
  con.add_macro(
      "r_fps",
      [&p] {
        double sum = 0;
        size_t n = 0;
        while (n < p.times.size() && sum < 1) sum += p.times.recent(n++);
        return std::to_string(sum > 0 ? std::lround(static_cast<double>(n) / sum) : 0L);
      },
      console::MacroKind::plain, "The frames drawn in the last second.");
  con.add_command("framestats",
                  "framestats [clear]: Prints the last frames' pacing in one line: the rate, its "
                  "spread, the hitches and the waits. clear starts the record again.",
                  [&p](console::Console& c, const console::Args& a) {
                    if (a.size() > 1 && a[1] == "clear") {
                      p.times.clear();
                      c.print("framestats: the record is empty; play a while, then framestats");
                      return;
                    }
                    c.print(pacing_text(p));
                  });
  con.set_command_related("framestats", "profile gpustats");
  con.add_command("profile",
                  "profile [count|stop]: Times the next frames part by part, 600 unless you give a "
                  "count. It reports each part's typical and worst cost and what made the slowest "
                  "frames slow; stop reports at once.",
                  [&p](console::Console& c, const console::Args& a) {
                    if (a.size() > 1 && a[1] == "stop") {
                      prof::frames_stop(p.profile);
                      if (p.profile.done) print_lines(c, prof::frames_report(p.profile));
                      p.profile.done = false;
                      return;
                    }
                    const int n = a.size() > 1 ? std::atoi(std::string(a[1]).c_str()) : 600;
                    if (n < 1 || n > 100000) {
                      c.print("profile: give a count of frames from 1 to 100000, or stop");
                      return;
                    }
                    prof::frames_start(p.profile, n);
                    c.print("profile: timing the next " + std::to_string(n) +
                            " frames; the report follows here");
                  });
  con.set_command_related("profile", "framestats gpustats");
}

void profile_tick(console::Console& con, Pacing& p) {
  if (!prof::frames_tick(p.profile)) return;
  print_lines(con, prof::frames_report(p.profile));
  p.profile.done = false;
}

uint64_t pace(const Window& window, Pacing& p, double gpu_wait_s) {
  const double was = p.refresh;
  p.refresh = refresh_hz(window);
  // Moved to a display on the other side of kThreeImagesHz: the swap chain's images again.
  if (was > 0 && (was >= kThreeImagesHz) != (p.refresh >= kThreeImagesHz))
    set_swap_images(window, swap_images(p.settings));
  p.cap = loop::cap_hz(loop::in_force(p.settings), p.refresh);
  const uint64_t before = now_ns();
  const int64_t at = p.grid.start_at(static_cast<int64_t>(before), p.cap);
  if (at > static_cast<int64_t>(before)) wait_until_ns(static_cast<uint64_t>(at));
  if (late_start_on(p)) {  // then just in time for the refresh
    const int64_t now = static_cast<int64_t>(now_ns());
    const int64_t late =
        p.phase.start_at(now, loop::interval_ns(p.refresh),
                         static_cast<int64_t>(core::num::round(p.settings.late_margin_ms * 1e6)));
    if (late > now) wait_until_ns(static_cast<uint64_t>(late));
  }
  const uint64_t start = now_ns();
  if (p.last_ns != 0)
    p.times.add(static_cast<double>(start - p.last_ns) * 1e-9,
                static_cast<double>(start - before) * 1e-9, gpu_wait_s,
                static_cast<double>(p.acquire_ns) * 1e-9);  // the last frame's acquire
  p.last_ns = start;
  p.acquire_ns = 0;  // this frame's, when it acquires
  return start;
}

void acquired(Pacing& p, uint64_t before_ns, uint64_t after_ns) {
  p.acquire_ns = after_ns - before_ns;
  if (p.acquire_ns > 500'000) p.phase.blank(static_cast<int64_t>(after_ns));  // it blocked
}

bool late_start_on(const Pacing& p) {
  const loop::PaceSettings s = loop::in_force(p.settings);
  return s.vsync && s.late_start && p.refresh > 0;
}

void frame_cost(Pacing& p, uint64_t cpu_ns, uint64_t gpu_span_ns) {
  if (cpu_ns + gpu_span_ns > 0) p.phase.cost(static_cast<int64_t>(cpu_ns + gpu_span_ns));
}

double game_dt(Pacing& p, double dt) {
  const loop::PaceSettings s = loop::in_force(p.settings);
  const bool on = s.vsync && s.steady && p.refresh > 0;
  return p.steady.step(dt, on ? 1 / p.refresh : 0);
}

std::string pacing_text(const Pacing& p) {
  using core::num::to_fixed;
  std::string line = "framestats: " + loop::summary_text(p.times.summarize());
  line += "; display " + (p.refresh > 0 ? to_fixed(p.refresh, 2) + " Hz" : std::string("? Hz"));
  line += ", cap " + (p.cap > 0 ? to_fixed(p.cap, 2) + " fps" : std::string("none"));
  const loop::PaceSettings s = loop::in_force(p.settings);
  line += ", vsync " + std::string(s.vsync ? "on" : "off");
  if (!p.present.empty()) line += " (" + p.present + ")";
  line += ", framelatency " + std::to_string(s.latency);
  if (s.low_latency > 0) line += ", lowlatency " + std::to_string(s.low_latency);
  line += ", steady " + std::string(p.settings.steady ? "on" : "off");
  if (late_start_on(p) && p.phase.count < loop::VsyncPhase::kCosts)
    line +=
        ", lag fix (still measuring: a frame's cost and the refresh come from presented frames)";
  else if (late_start_on(p))
    line += ", lag fix (frame " + to_fixed(static_cast<double>(p.phase.worst()) / 1e6, 2) +
            " ms + " + to_fixed(p.settings.late_margin_ms, 2) + " ms spare)";
  return line;
}

}  // namespace ge::platform
