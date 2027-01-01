// THE WINDOW'S OWN SETTINGS, for any game with a window: whether it covers the screen and which
// display it covers (`vid_fullscreen`, `vid_display`), the command that lists the displays
// (`vid_displays`), the mode it is covered in (`vid_resolution`, `vid_modelist`; tried before it is
// kept, screen_settings.hpp), whether it minimises when another window takes the focus
// (`vid_minimize`), the game's sound (`volume`, 0..1, the master; `s_effectsvolume` and
// `s_ambientvolume` the faders under it, audio/faders.hpp) and when it is heard
// (`s_autofocus`: 0 always, 1 not while the window is minimised, 2 only while it has the focus),
// the window's border and title bar, its place above the others and its edges (`vid_noborder`,
// `vid_alwaysontop`, `vid_noresize`) and its size and place (`vid_geometry`,
// `WxH+X+Y`; `follow_window_cvars` applies them all), and the sound device (`s_device`, `s_devices`
// lists them; `follow_sound_device`). A game binds them once before its config runs, follows
// `fullscreen` each frame and reads `display` when it goes fullscreen; a setting only one game has
// (a campaign's scores key) stays in that game, bound beside these.
//
// ge:summary The window's settings for any game: vid_fullscreen, vid_display, volume, s_autofocus
// ge:keywords vid_fullscreen vid_display vid_displays fullscreen display window cvars volume
// ge:keywords window-cvars add_window_cvars s_autofocus heard_volume minimised unfocused
// ge:keywords alt-enter alt_enter vid_noborder vid_alwaysontop vid_noresize
// ge:keywords follow_window_cvars window_style borderless always-on-top vid_geometry
// ge:keywords window_place_of window-size window-position geometry s_device s_devices
// ge:keywords sound-device follow_sound_device al_device s_enable no-sound
// ge:keywords s_effectsvolume s_ambientvolume effects-volume ambience-volume fader heard
// ge:keywords vid_minimize vid_flip_on_switch minimise-on-focus-loss alt-tab vid_hdr hdr edr
// ge:keywords m_grab grab-mouse s_hrtf hrtf binaural headphones s_swapstereo swap-stereo
// ge:keywords s_acoustics room-acoustics grab_allowed two_ears_on
// ge:skill platform console
// ge:test tests/platform_window_cvars_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "console/console.hpp"
#include "platform/audio.hpp"
#include "platform/screen_settings.hpp"
#include "platform/window.hpp"

namespace ge::platform {

struct WindowCvars {
  // vid_fullscreen: 0 a window, N the whole screen in mode N of vid_modelist (counted from 1);
  // the window follows it each frame. vid_fullscreen_last: the mode Alt+Enter goes back to (kept
  // from the last vid_fullscreen above 0). vid_modelist: the modes, `desktop` or WxH[@Hz][:bpp].
  int fullscreen = 0;
  int fullscreen_back = 1;
  std::string modelist = "desktop";
  // vid_resolution: the mode vid_fullscreen 1 covers the screen in, by name: `WxH@Hz`, `desktop`
  // (the display's own), or "" (mode 1 of vid_modelist). What a menu's lists write.
  std::string resolution;
  bool hwgamma = false;  // vid_hwgamma: asked for; this platform has no gamma ramp, so set back
  int display = 0;
  // vid_minimize: a full-screen window minimises when another window takes the
  // focus, the display back in the desktop's own mode; followed each frame.
  bool minimize_on_focus_loss = true;  // the cvar's default: 0 on a Mac
  // vid_hdr: 1 asks for HDR output where the display shows it (platform::hdr_display) and the GPU's
  // swap chain takes 16-bit float (gpu/modern.hpp's verdict); read when the window's surface is
  // made, so a change takes the next start. 0 SDR (the default).
  bool hdr = false;
  int minimize_applied = -1;  // what `follow_window_cvars` last set (-1 not yet)
  double volume = 0.7;        // the master over every sound but the music (audio/faders.hpp)
  // s_effectsvolume, s_ambientvolume: the faders under `volume` (audio/faders.hpp's buses).
  double effects = 1, ambience = 1;
  int sound = 1;       // s_enable: 0 no sound at all, 1 and 2 the sound on
  int auto_focus = 0;  // s_autofocus
  // THE MOUSE AND THE SOUND'S EXTRAS: m_grab (0 the mouse taken only
  // while the window covers the screen; 1 and 2 in a window too, 1 the default), s_hrtf (0 off, 1
  // as the sound device chooses, which no platform here reports, so off; 2 the two-ear mix, for
  // headphones), s_swapstereo (the whole mix's left and right swapped at its output, after the
  // room and the two-ear mix) and s_acoustics (sounds echo by the room they are in, the default).
  // Each takes the next frame.
  int grab = 1;
  int hrtf = 0;
  bool swap_stereo = false;
  bool acoustics = true;
  // vid_noborder (drops the border and title bar), vid_alwaysontop,
  // vid_noresize: the window's style (`window_style`), followed each frame.
  bool no_border = false, on_top = false, no_resize = false;
  // vid_geometry: the window's size and place, `WxH+X+Y` ("" as the game opened it).
  std::string geometry;
  // s_device: the sound device by name ("" the system's default; "?" lists them), and the one
  // `follow_sound_device` last asked for.
  std::string sound_device, sound_applied;
  // What `follow_window_cvars` last set the window to.
  std::string modes_applied = "desktop";
  WindowStyle style_applied;
  // The displays there are and the screen on trial (screen_settings.hpp).
  ScreenState screen;
};

// `WxH`, `WxH+X+Y` or `+X+Y` (X and Y signed, from the desktop's top left) as a place; false for
// anything else, the empty text too.
bool window_place_of(std::string_view text, WindowPlace& out);
// Mode `n` (from 1) of a vid_modelist: false for `desktop` (the desktop's own mode), past the
// list's end, or an entry malformed or out of bounds (width 320..8192, height 240..8192, at most
// 1000 Hz and 32 bits), with why in `*why` (the desktop's own mode is used instead).
bool full_mode_of(std::string_view list, int n, FullMode& out, std::string* why = nullptr);
// The vid_modelist a display offers: `desktop`, then each of its modes (only `desktop` headless).
std::string default_modelist();

// The cvars over `w` (it must outlive `con`), and `vid_displays`.
void add_window_cvars(console::Console& con, WindowCvars& w);
// Whether the mouse may be taken now, by m_grab: always but at 0, where only a window covering the
// screen takes it.
bool grab_allowed(const WindowCvars& w, bool covers_screen);
// Whether the two-ear mix is on, by s_hrtf (1 asks the device, which says nothing here: off).
bool two_ears_on(const WindowCvars& w);
// Whether the game is heard now: not while `s_enable` is 0 or `s_autofocus` silences a window
// that is minimised (1 or 2) or has not the focus (2). The music too (audio/faders.hpp's `heard`).
bool heard(const WindowCvars& w, bool focused, bool minimised);
// The loudness heard now: `volume` while `heard`, else 0.
double heard_volume(const WindowCvars& w, bool focused, bool minimised);

// The style the settings ask of the window.
WindowStyle window_style(const WindowCvars& w);
// Once a frame: the window follows the settings that changed since it last did (its screen by
// `follow_screen`, its style while in a window); a full screen the platform refuses sets
// `vid_fullscreen` back.
// With `sound` and `con`, `follow_sound_device` too.
void follow_window_cvars(Window& window, WindowCvars& w, AudioOut* sound = nullptr,
                         console::Console* con = nullptr);
// Once a frame: the sound moved to `s_device` when it changed (a device not there said on `con`,
// the sound left where it was); `?` lists the devices on `con` and puts the setting back.
void follow_sound_device(AudioOut* out, WindowCvars& w, console::Console& con);

// ALT+ENTER: the window in and out of full screen, whatever the binds say (`vid_fullscreen`
// flipped as typed). True when this frame's keys asked for it.
bool alt_enter(const InputSnapshot& in, console::Console& con);

}  // namespace ge::platform
