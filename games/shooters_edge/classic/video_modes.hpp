// A CLASSIC GAME'S VIDEO MODE BY NUMBER: the settings a classic game's configs and menus set the
// window's size with, onto the engine's window settings. A mode number picks a size from the
// game's own table (each game has its own), `-1` the custom width and height; the refresh rate
// asked for picks among the display's full-screen modes. When any of them changes:
//
// - in a window, the window takes that size (`vid_geometry`, its place on the desktop kept);
// - on the full screen, the display's mode of that size (and rate, when one is asked for) in
//   `vid_modelist` is picked (`vid_fullscreen`); a size the display lacks keeps the mode it has.
//
// Nothing moves when the settings are registered, nor while the configs a game runs as it starts
// set them (`ClassicModeQuiet`): those restate the mode the game was saved with, and the window
// comes back at the size it was saved with (`vid_geometry`). Only the player's change, in the menu,
// the console or on the command line, resizes it. The list command prints the game's table, each
// mode by its number.
//
// ge:summary A classic game's video mode by number onto the window's size and full-screen mode
// ge:keywords video-mode r_mode mode-table custom-width custom-height display-refresh modelist
// ge:keywords add_classic_mode_settings classic_mode_size classic_modelist_pick vid_geometry
// ge:keywords classic-mode-quiet start-configs window-size-kept
// ge:skill classic console
// ge:test tests/classic_video_modes_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "console/console.hpp"

namespace ge::classic {

struct ClassicMode {
  int width = 0, height = 0;
  std::string_view note;  // what the game's list adds after the size ("wide"), or empty
};

struct ClassicModeSettings {
  std::string_view mode = "r_mode";
  std::string_view custom_width = "r_customwidth", custom_height = "r_customheight";
  std::string_view refresh = "r_displayrefresh";
  std::string_view list = "modelist";
  std::span<const ClassicMode> table;
  int fallback_mode = 3;
  int fallback_width = 1600, fallback_height = 1024;
};

// The size mode `mode` names: the table's, or `custom_w` by `custom_h` for -1. False for a
// number the table lacks or a custom size under 1.
bool classic_mode_size(std::span<const ClassicMode> table, int mode, int custom_w, int custom_h,
                       int& width, int& height);

// The full-screen mode (1 the first word) of `modelist` (vid_modelist's words: desktop, WxH,
// WxH@Hz, WxH@Hz:bpp, WxH:bpp@Hz) of that size, and of that rate when `hz` is above 0; 0 none.
int classic_modelist_pick(std::string_view modelist, int width, int height, int hz);

// `vid_geometry` with its size set to `width` by `height`, its place on the desktop kept.
std::string classic_geometry_with_size(std::string_view geometry, int width, int height);

// The settings and the list command, registered on `c`, each change applied as above.
void add_classic_mode_settings(ge::console::Console& c, const ClassicModeSettings& s);

// While one lives, a change of the settings is stored and moves nothing (a game's start configs).
struct ClassicModeQuiet {
  ClassicModeQuiet();
  ~ClassicModeQuiet();
  ClassicModeQuiet(const ClassicModeQuiet&) = delete;
  ClassicModeQuiet& operator=(const ClassicModeQuiet&) = delete;
};

}  // namespace ge::classic
