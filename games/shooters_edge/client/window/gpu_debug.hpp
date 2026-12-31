// THE WINDOW'S PART OF `gpudebug` (render/gpu_debug.hpp: the frame without the console, its notes
// below it, copied to the clipboard for an agent): the game's own notes and the console's switch.
//
// - THE NOTES (`gpu_debug_notes`), after the engine's (the time, the build, the frame) and before
//   its "# gpu": # where: the game and the map, the player's place, view angles and speed in map
//   units (or the view watched in a recording), the eye in metres, and getpos' lines
//   (view_from.hpp): `setpos` to stand there again, the picture lab's `--views` and the
//   `r_viewfrom` that draws the same picture again; # look: vid_classic and the window's size.
// - `gfx_info_lines`: what `gfxinfo` prints (the card, the mode, the picture's settings).
// - `draw_console_shown`: the console drawn unless gpudebug is taking the frame.
//
// ge:summary Shooter's Edge's gpudebug notes: where the player stands and looks, the look
// ge:keywords gpudebug notes where viewfrom draw_console_shown gpu_debug_notes agent report
// ge:keywords gfxinfo gfx_info_lines graphics-card
// ge:skill shooter render
// ge:test tests/shooters_edge_gpu_debug_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "console/cvar.hpp"
#include "console/view.hpp"
#include "shooters_edge/client/chat/place_seen.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/view_from.hpp"
#include "shooters_edge/client/window/loading_screen.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// What the notes read. Each pointer must outlive the console.
struct GpuDebugSources {
  const ViewFrom* view_from = nullptr;
  const Listen* listen = nullptr;
  const PlaceSeen* seen = nullptr;
  const bool* classic = nullptr;  // vid_classic
  const int *width = nullptr, *height = nullptr;
};

// The game's notes (# where, # look) as `gpudebug` adds them.
std::vector<std::string> gpu_debug_notes(const GpuDebugSources& s);

// `gfxinfo`'s lines: the graphics card (`card`; null: none), its driver and the way it is
// driven, the window's size, then each picture setting `cvars` holds of the ones that shape what
// a card is asked for (vid_fullscreen, the gamma, the textures' detail and filter, the overbright
// bits, vid_ref and r_quality).
struct GfxCard {
  std::string name, driver, backend;  // "llvmpipe (...)", "Mesa ...", "vulkan"
  bool software = false;
  uint32_t vendor_id = 0, device_id = 0;
};
std::vector<std::string> gfx_info_lines(const GfxCard* card, int width, int height,
                                        const ge::console::Cvars& cvars);

// The console drawn as the window draws it, unless gpudebug is taking this frame (`hidden`:
// render/gpu_debug.hpp's `GpuDebug::shot.hiding()`).
inline void draw_console_shown(bool hidden, ge::ui::DrawList& list,
                               const ge::console::ConsoleView& view,
                               const menu::ClassicConsole& look, LoadingScreen& shell, int w, int h,
                               double t) {
  if (!hidden) draw_shell_console(list, view, look, shell, w, h, t);
}

}  // namespace shooters_edge::client
