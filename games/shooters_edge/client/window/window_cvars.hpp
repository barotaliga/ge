// THE WINDOW'S SETTINGS IN THIS GAME: the engine's (`platform/window_cvars.hpp`: vid_fullscreen,
// vid_display, vid_displays, volume) and the game's own beside them: whether the scores key in a
// campaign also shows the level's figures (`scr_levelstats`). And vid_hdr's surface: made in 16-bit
// float on an HDR display and followed each frame; with vid_sidepresent, shown by the Vulkan side
// device's own swap chain (M105m's native presenter), which Reflex and Anti-Lag on Vulkan need.
//
// ge:summary The window's console settings: the engine's and scr_levelstats
// ge:keywords window-cvars scr_levelstats level-stats vid_hdr open_surface follow_display_hdr
// ge:keywords vid_sidepresent native-presenter side-present open_side_present vulkan-side
// ge:keywords vid_framegen frame-generation
// ge:skill platform shooter
#pragma once

#include <memory>

#include "console/console.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/surface.hpp"
#include "platform/window.hpp"
#include "platform/window_cvars.hpp"

namespace shooters_edge::client {

struct WindowCvars : ge::platform::WindowCvars {
  bool level_stats = true;
  bool show_pause = true;     // scr_showpause
  bool show_turtle = false;   // showturtle: the slow-frame turtle
  double host_framerate = 0;  // host_framerate: game seconds a frame (0: the real time)
  double print_speed = 8;     // scr_printspeed: a finale's characters a second
  bool side_present = false;  // vid_sidepresent: frames shown by the Vulkan side device, at start
  // vid_framegen: a frame made between two drawn (window_frame_gen.hpp): 0 off, 1 by the best
  // maker here, 2 by the engine's own.
  int frame_gen = 0;
  bool frame_gen_always = false;  // vid_framegen_always: made even where it does not pay
};

// The engine's window cvars and scr_levelstats over `w` (it must outlive `con`).
void add_window_cvars(ge::console::Console& con, WindowCvars& w);

// The window's surface made: with `hdr` (vid_hdr) and an HDR display under the window, a 16-bit
// float swap chain with the window's layer asked for values past white, and the worlds' HDR set.
// With `side` (vid_sidepresent, opened by the caller), the frames then go through its own swap
// chain (`Surface::present_by_side`); where it cannot show them, Dawn's swap chain stays and the
// reason is logged once.
bool open_surface(ge::gpu::Device& device, const ge::platform::Window& window, bool hdr,
                  ge::gpu::Surface& surface);
// vid_sidepresent at start, after the surface's first `configure`: the Vulkan side device opened on
// the GPU `device` draws with and the surface's frames moved onto its swap chain, the vendor's
// low-latency mode asked of it with `low_latency` (vid_lowlatency at start). Off in classic mode
// (vid_classic, r_quality 0): the original's picture keeps the usual swap chain. Null where it is
// off or cannot run (no Vulkan, another GPU, a driver that cannot present), one log line saying
// why; the surface keeps Dawn's.
std::unique_ptr<ge::gpu::VulkanSide> open_side_present(ge::gpu::Device& device,
                                                       const ge::platform::Window& window, bool on,
                                                       bool classic, bool hdr, bool low_latency,
                                                       ge::gpu::Surface& surface);
// Each frame: an HDR surface's white and headroom followed as the display reports them (they move
// with the window and a Mac's brightness); nothing on an SDR surface.
void follow_display_hdr(const ge::platform::Window& window, ge::gpu::Surface& surface);

}  // namespace shooters_edge::client
