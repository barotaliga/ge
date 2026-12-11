// A WINDOW'S FRAME PACING, whole: the player's settings as cvars, the cap's wait on the real clock
// and the record of how the frames came (the arithmetic is loop/pacing.hpp's). A game's part is
// its wiring: `add_pacing_cvars` before its config runs, then a frame loop of
//
//   const double gpu_s = gate.wait(device, loop::in_force(pacing.settings).latency);
//   ge::platform::pace(window, pacing, gpu_s);   // the cap waited, the interval recorded
//   ... poll the input, step, draw, present ... gate.submitted(device);
//
// and, when `pacing.settings.vsync` or `latency` changed, the surface configured again
// (gpu/surface.hpp) and `set_swap_images(window, swap_images(pacing.settings))`. The swap chain
// stays at two images until latency 3, except on a display of 120 Hz or more, which always gets
// three (`kThreeImagesHz`, platform/window.hpp: there a refresh is shorter than a frame's CPU and
// GPU time end to end, and two images made every other frame wait a whole refresh in the
// acquire). The gate, not the images, bounds the frames in flight. Waiting BEFORE the input is read
// is the point: the time a frame spends waiting is time its input does not age.
//
// THE CVARS (all archived: the player's to keep):
// - `vid_vsync 1`: present at the display's refresh; 0 as soon as drawn (tearing where the
//   platform allows it, the least lag).
// - `cl_maxfps 0`: a cap in frames a second; 0 none.
// - `cl_maxfps_hz 0`: the cap as a multiple of the display's refresh (1 the refresh, 2 twice);
//   it wins over cl_maxfps while the platform knows the refresh; 0 off.
// - `vid_framelatency 2`: GPU frames queued when a frame reads its input, 1..3; the swap chain
//   holds two images (three at 3) where the platform takes it (`swap_images`).
// - `vid_steady 1`: at vsync the game's frame time in whole refreshes (loop::SteadyClock): read it
//   through `game_dt`.
// - `vid_vsync_lagfix 0`: 1 starts each vsynced frame just in time for its refresh
//   (loop::VsyncPhase): the least lag vsync can give, for frames well under a refresh.
//   `vid_vsync_lagfix_spare 1` is the spare time it leaves, ms: raise it if the graph shows misses.
// - `vid_lowlatency 0`: the low-latency mode over the settings above (loop::in_force): 1 one frame
//   in flight and the just-in-time start; 2 that with vsync off under a cap just below the refresh.
//   What a frame reads is `loop::in_force(settings)`: the surface's vsync, the gate's latency.
// - `scr_showfps 0`: 1 the frame rate in a corner, 2 with the last frames' times as a graph.
// - `framestats` (a command): the last frames summarised in one line (loop::summary_text), with the
//   refresh, the cap and the present mode; `framestats clear` starts the record again.
//
// ge:summary The window's frame pacing: the pacing cvars, the cap waited, the frames recorded
// ge:keywords pacing frame-pacing add_pacing_cvars vid_vsync cl_maxfps cl_maxfps_hz
// ge:keywords vid_framelatency scr_showfps framestats frame-cap refresh-multiple pace
// ge:keywords vid_steady game_dt vid_vsync_lagfix vid_vsync_lagfix_spare late-start acquired
// ge:keywords vid_lowlatency low-latency in_force
// ge:keywords frame_cost vsync-lag frame-cost gpu-span three-drawables swap-images
// ge:skill platform perf
// ge:test tests/platform_pacing_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "loop/pacing.hpp"
#include "platform/window.hpp"
#include "prof/frames.hpp"

namespace ge::console {
class Console;
}  // namespace ge::console

namespace ge::platform {

struct Pacing {
  loop::PaceSettings settings;  // the cvars write it
  // What a frame reads: the settings with vid_lowlatency's overrides (loop::in_force).
  loop::PaceSettings in_force() const { return loop::in_force(settings); }
  int32_t show = 0;  // scr_showfps
  loop::FramePacer grid;
  loop::FrameTimes times;
  double refresh = 0;    // the display's refresh, Hz, read by the last `pace` (0: unknown)
  double cap = 0;        // the cap in force at the last `pace`, Hz (0: none)
  uint64_t last_ns = 0;  // when the last frame started
  std::string present;   // the present mode in use, for `framestats` ("fifo", "immediate")
  loop::SteadyClock steady;
  loop::VsyncPhase phase;      // the late start's refreshes and frame costs
  uint64_t acquire_ns = 0;     // this frame's wait in the swap chain's acquire (not its cost)
  prof::FrameProfile profile;  // `profile N`: the next N frames by zone (prof/frames.hpp)
};

// The pacing cvars over `p` (it must outlive `con`), the `framestats` command and `profile`.
void add_pacing_cvars(console::Console& con, Pacing& p);

// At the TOP of the window's loop, before any zone opens: the frame before closed in a running
// `profile`, and its report printed to `con` once the frames asked for are in.
void profile_tick(console::Console& con, Pacing& p);

// The start of a frame: the display's refresh read, the cap waited for, the interval since the
// last frame recorded with the waits (`gpu_wait_s` the frame gate's). Returns the frame's start,
// ns on now_ns's clock.
uint64_t pace(const Window& window, Pacing& p, double gpu_wait_s = 0);

// THE LATE START's measurements (vid_vsync_lagfix): `acquired` with the times around the swap
// chain's acquire (one that blocked returned at a refresh), and, while `late_start_on`,
// `frame_cost` with what the frame itself cost: its CPU time from its start (`pace`) to its
// submit less the acquire's wait (`acquire_ns`: a wait for the display is never a cost; counted,
// a blocked acquire made the frame look a refresh long and the late start give up), and its
// GPU work's span from the frame's own timestamps (gpu/timer.hpp). The two are
// added: the late start needs the frame's start far enough ahead of the refresh for the CPU to
// build it and the GPU to draw it after. NEITHER WAITS: the window never blocks on its GPU to
// measure a frame, which would serialize the CPU and the GPU (a latency of 1, the rate halved
// on a GPU-bound frame), and a wall-clock time to an idle GPU counts the previous frame's queued
// work and the display's wait as this frame's (on Metal three to four times the frame).
void acquired(Pacing& p, uint64_t before_ns, uint64_t after_ns);
bool late_start_on(const Pacing& p);
void frame_cost(Pacing& p, uint64_t cpu_ns, uint64_t gpu_span_ns);

// The game's time for a frame measured as `dt` s: whole refreshes when vsync and `vid_steady` are
// on and the refresh is known (loop::SteadyClock), else `dt`.
double game_dt(Pacing& p, double dt);

// The swap chain's images the settings ask for: 2, or 3 at vid_framelatency 3 (a display of
// kThreeImagesHz or more gets 3 whatever this says: set_swap_images, platform/window.hpp).
inline int swap_images(const loop::PaceSettings& s) {
  return loop::in_force(s).latency >= 3 ? 3 : 2;
}

// `framestats`'s line.
std::string pacing_text(const Pacing& p);

}  // namespace ge::platform
