// THE WINDOW'S SETTINGS IN THIS GAME: the engine's (`platform/window_cvars.hpp`: vid_fullscreen,
// vid_display, vid_displays, volume) and the game's own beside them: whether the scores key in a
// campaign also shows the level's figures (`scr_levelstats`). And vid_hdr's surface: made in 16-bit
// float on an HDR display and followed each frame.
//
// ge:summary The window's console settings: the engine's and scr_levelstats
// ge:keywords window-cvars scr_levelstats level-stats vid_hdr open_surface follow_display_hdr
// ge:skill platform shooter
#pragma once

#include "console/console.hpp"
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
};

// The engine's window cvars and scr_levelstats over `w` (it must outlive `con`).
void add_window_cvars(ge::console::Console& con, WindowCvars& w);

// The window's surface made: with `hdr` (vid_hdr) and an HDR display under the window, a 16-bit
// float swap chain with the window's layer asked for values past white, and the worlds' HDR set.
bool open_surface(ge::gpu::Device& device, const ge::platform::Window& window, bool hdr,
                  ge::gpu::Surface& surface);
// Each frame: an HDR surface's white and headroom followed as the display reports them (they move
// with the window and a Mac's brightness); nothing on an SDR surface.
void follow_display_hdr(const ge::platform::Window& window, ge::gpu::Surface& surface);

}  // namespace shooters_edge::client
