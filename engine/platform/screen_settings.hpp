// THE SCREEN A PLAYER CHOSE: which display, covered in which mode, or a window of which size; put
// on trial before it is kept, and answered sensibly when the display is no longer there. The
// settings are window_cvars.hpp's (`vid_fullscreen`, `vid_resolution`, `vid_display`,
// `vid_geometry`); this file turns them into what the window does.
//
// ON TRIAL. `try_screen` shows a choice without writing a setting; `keep_screen` writes it. Nobody
// keeping it within `kTrialSeconds`, `undo_screen`, or a setting changed meanwhile ends the trial,
// and the window goes back. Since the settings never held it, a game that quits or is killed in a
// mode its display cannot show starts next time as before.
//
// A DISPLAY UNPLUGGED, or one that does not list the mode asked for (a monitor swapped, a laptop
// taken from its desk): the display there is covered in its own mode. The settings keep what the
// player chose, so plugging it in again brings the choice back.
//
// A game's menu: a `WindowDesk` handed to `ui::ScreenRows` (ui/screen_rows.hpp). The console:
// `vid_modes`, `vid_try`, `vid_keep`, `vid_back`.
//
// ge:summary The chosen screen: planned on the displays there are, tried before it is kept
// ge:keywords screen-settings vid_resolution vid_try vid_keep vid_back vid_modes trial revert
// ge:keywords keep-settings display-unplugged hot-plug fallback plan_full follow_screen
// ge:keywords screen_settling mode-change freeze frozen-picture hitch
// ge:keywords try_screen keep_screen undo_screen window_desk refresh-rate resolution
// ge:skill platform ui
// ge:test tests/platform_screen_settings_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "platform/window.hpp"
#include "ui/screen_modes.hpp"
#include "ui/screen_rows.hpp"

namespace ge::console {
class Console;
}

namespace ge::platform {

struct WindowCvars;  // window_cvars.hpp

inline constexpr double kTrialSeconds = 15;

// The four settings a screen is made of, as their cvars hold them.
struct ScreenWant {
  int fullscreen = 0;
  std::string resolution;  // vid_resolution
  int display = 0;
  std::string geometry;
  bool operator==(const ScreenWant&) const = default;
};

// The displays as last read, and the choice on trial.
struct ScreenState {
  std::vector<ui::ScreenFacts> screens;
  int under = 0;  // the display the window is on, from 1
  int window_width = 0, window_height = 0;
  bool known = false;  // read once
  uint32_t moved = 0;  // `displays_moved` when they were
  ScreenWant applied;  // what the window was last told
  bool on_trial = false;
  bool clock_runs = false;  // the seconds start when the choice is on the screen
  ScreenWant trial, before;
  uint64_t until_ns = 0;
  bool going_back = false;  // a trial ended unkept: the window's size before it is due
  int was_width = 0, was_height = 0;
  uint64_t changed_ns = 0;  // when full screen, its mode or the displays last changed; 0: never
};

// How the screen is covered: `display` for `set_fullscreen`, and its mode, or its own.
struct FullPlan {
  int display = 0;
  bool own_mode = true;
  FullMode mode;
  std::string why;  // the player's words when the settings could not be had; else ""
};
FullPlan plan_full(const ScreenWant& want, std::string_view modelist,
                   const std::vector<ui::ScreenFacts>& screens, int under);

ScreenWant want_of(const WindowCvars& w);
// A choice as settings (`before`: the window's place is kept), and the settings as a choice.
ScreenWant want_for(const ui::ScreenChoice& choice, const ScreenWant& before);
ui::ScreenChoice choice_now(const WindowCvars& w);

void try_screen(WindowCvars& w, const ui::ScreenChoice& choice, uint64_t now_ns);
double trial_left(const WindowCvars& w, uint64_t now_ns);  // seconds, 0 with no trial
void keep_screen(WindowCvars& w, console::Console& con);
void undo_screen(WindowCvars& w);
// What the window should show now, a trial that is over ended first.
ScreenWant screen_wanted(WindowCvars& w, uint64_t now_ns);

// Whether the window covers the screen now, a choice on trial too (`vid_fullscreen` says only
// what was kept).
bool covers_screen(const WindowCvars& w);

// Whether the picture stands still because the screen is changing: entering, leaving or changing a
// full-screen mode holds the frames back for a second or more, and so does a display coming or
// going. What reports a frozen picture leaves these seconds out.
inline constexpr double kSettleSeconds = 3;
bool screen_settling(const WindowCvars& w, uint64_t now_ns);

// Once a frame, by `follow_window_cvars`: the displays read again when one came or went, and the
// window told what changed.
void follow_screen(Window& window, WindowCvars& w, console::Console* con);

void add_screen_commands(console::Console& con, WindowCvars& w);

// The window's settings as a menu's rows ask them. Both references outlive it.
class WindowDesk : public ui::ScreenDesk {
 public:
  WindowDesk(WindowCvars& w, console::Console& con) : w_(w), con_(con) {}
  const std::vector<ui::ScreenFacts>& screens() const override;
  int screen_under() const override;
  ui::ScreenChoice now() const override { return choice_now(w_); }
  void try_out(const ui::ScreenChoice& c) override { try_screen(w_, c, now_ns()); }
  double trial_left() const override { return platform::trial_left(w_, now_ns()); }
  void keep() override { keep_screen(w_, con_); }
  void go_back() override { undo_screen(w_); }

 private:
  WindowCvars& w_;
  console::Console& con_;
};

}  // namespace ge::platform
