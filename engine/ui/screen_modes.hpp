// WHAT A DISPLAY CAN SHOW, AS LISTS A PLAYER PICKS FROM: a display's full-screen modes sorted into
// aspect ratios, the sizes of one aspect ratio and the refresh rates of one size, and how a pick
// moves when one of the three changes. Plain numbers: the platform layer hands the modes in
// (platform/window_cvars.hpp), a menu shows them (ui/screen_rows.hpp), and a test invents them.
//
// A `ScreenChoice` is what the player chose: a window of a size, the whole screen in the display's
// own mode (borderless: no mode change), or the whole screen in a mode of his. A mode as text is
// `WxH@Hz` (`mode_text`), the form `vid_resolution` keeps.
//
// ge:summary A display's modes as lists: aspect ratios, resolutions, refresh rates, and the pick
// ge:keywords screen-modes display-modes resolution refresh-rate aspect-ratio video-modes
// ge:keywords vid_resolution fullscreen borderless window-size monitor aspect_of screen-choice
// ge:skill ui platform
// ge:test tests/ui_screen_rows_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ge::ui {

struct ScreenMode {
  int width = 0, height = 0;
  int hz = 0;  // whole hertz; 0 any
  bool operator==(const ScreenMode&) const = default;
};

// One display: its name, its own (desktop) mode and the full-screen modes it lists, in pixels, and
// its desktop's size in a window's units (fewer than the pixels on a Mac's screen; 0: the same).
struct ScreenFacts {
  std::string name;
  ScreenMode own;
  std::vector<ScreenMode> modes;
  int desk_width = 0, desk_height = 0;
  ScreenMode desk() const { return desk_width > 0 ? ScreenMode{desk_width, desk_height, 0} : own; }
};

enum class ScreenCover : uint8_t { window, borderless, full };

struct ScreenChoice {
  ScreenCover cover = ScreenCover::window;
  int display = 0;  // from 1; 0 the one the window is on
  ScreenMode mode;  // the window's size, or the mode (borderless: the display's own)
  bool operator==(const ScreenChoice&) const = default;
};

// "WxH@Hz" ("WxH" when `hz` is 0), and back; false when malformed or of no size.
std::string mode_text(const ScreenMode& mode);
bool mode_of(std::string_view text, ScreenMode& out);

// The ratio a size is sold as: "4:3", "5:4", "3:2", "16:10", "16:9", "21:9", "32:9" (an
// ultra-wide's exact ratio varies), "Portrait" when higher than wide, else "Other".
std::string_view aspect_of(int width, int height);

// What `cover` offers on a display: its modes, or for a window the sizes that fit on its desktop
// (the display's and a few common ones). `keep`, when it has a size, is in the list whatever the
// display says, so a mode the player typed stays shown.
std::vector<ScreenMode> offered(const ScreenFacts& on, ScreenCover cover, const ScreenMode& keep);

// The lists, without repeats: aspect ratios narrow to wide; an aspect ratio's sizes, largest
// first (hz 0); a size's rates, fastest first.
std::vector<std::string_view> aspects_in(const std::vector<ScreenMode>& modes);
std::vector<ScreenMode> sizes_in(const std::vector<ScreenMode>& modes, std::string_view aspect);
std::vector<int> rates_in(const std::vector<ScreenMode>& modes, int width, int height);

// The offered mode nearest `want`: its size when offered, else the nearest in height then width;
// its rate when that size has it, else the next faster, else the fastest (also for `hz` 0).
// `aspect` "" any. `want` itself when nothing is offered.
ScreenMode nearest_mode(const std::vector<ScreenMode>& modes, const ScreenMode& want,
                        std::string_view aspect = {});

// Whether `on` lists the mode (any rate when `hz` is 0).
bool lists_mode(const ScreenFacts& on, const ScreenMode& mode);

}  // namespace ge::ui
