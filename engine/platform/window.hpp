// THE WINDOW AND ITS INPUT: the one place a native window is opened, its events read and its
// native handles handed to the GPU's surface. Everything above this sees plain structs: a
// `NativeWindow` (what engine/gpu needs to make a surface), an `InputSnapshot` (what the
// frame's input was) and a monotonic clock for the frame's delta. SDL3 is the implementation
// (window.cpp) and nothing else in the tree includes it.
//
// Fall Line's needs set the scope: one window, resizable, high pixel density, keyboard and
// pointer, focus (which pauses the run clock, engine/loop/run_clock.hpp) and quit. Every input
// device as engine/input events (gamepads, joysticks, wheels, raw mice, touch) is devices.hpp's,
// read in the same pump.
//
// HEADLESS: a test or a lab never opens a window. `display_available()` says whether this
// process can; a test that needs one skips when it cannot.
//
// ge:summary The window, its native handles, per-frame input snapshot and the frame clock
// ge:keywords platform window sdl native-window surface-handles input keyboard pointer mouse
// ge:keywords focus quit resize pixel-size hidpi input-snapshot poll clock ticks monotonic
// ge:keywords headless display_available open_window poll_input now_ns prefs_dir prefs user-dir
// ge:keywords app_dir executable-folder base-path
// ge:keywords fullscreen set_fullscreen displays external-monitor pick_folder folder_picked
// ge:keywords folder-dialog file-dialog folder-chooser run_app app-entry uikit ios-main
// ge:keywords refresh_hz refresh-rate promotion wait_until_ns precise-sleep set_swap_images
// ge:keywords maximum-drawable-count swap-images set_window_style window-style borderless
// ge:keywords always-on-top resizable set_window_place window-place window-size window-position
// ge:keywords screens screen-facts display_under displays_moved unplugged hot-plug window_size
// ge:keywords set_pointer_picture pointer_has_picture custom-cursor colour-cursor mouse-pointer
// ge:skill platform
// ge:test tests/platform_window_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ge::input {
struct Queue;
}
namespace ge::ui {
struct PointerPicture;  // ui/pointer.hpp
struct ScreenFacts;     // ui/screen_modes.hpp
}  // namespace ge::ui

namespace ge::platform {

class Devices;  // devices.hpp

// What the GPU's surface is made from. Exactly the handles of `kind` are set.
struct NativeWindow {
  enum class Kind : uint8_t { none, x11, wayland, metal, win32, canvas };
  Kind kind = Kind::none;
  void* display = nullptr;       // x11: Display*; wayland: wl_display*
  uint64_t x11_window = 0;       // x11: the Window id
  void* surface = nullptr;       // wayland: wl_surface*; win32: HWND
  void* instance = nullptr;      // win32: HINSTANCE
  void* metal_layer = nullptr;   // metal: CAMetalLayer*
  const char* canvas = nullptr;  // canvas (the web): the page's canvas by CSS selector, "#view"
};

// A key, numbered by its USB HID usage (the physical key, whatever the layout): the index into
// `InputSnapshot::held`. Only the keys something reads are named.
enum class Key : uint8_t {
  a = 4,
  c = 6,
  d = 7,
  r = 21,
  s = 22,
  w = 26,
  enter = 40,
  escape = 41,
  backspace = 42,
  tab = 43,
  space = 44,
  f1 = 58,
  f2 = 59,
  f3 = 60,
  f4 = 61,
  f5 = 62,
  f6 = 63,
  del = 76,
  right = 79,
  left = 80,
  down = 81,
  up = 82,
};
inline constexpr int kKeyCount = 512;

// One frame's input, rebuilt by `poll_input`. `held` is the state after this frame's events;
// `pressed` is true for a key that went down during this frame.
struct InputSnapshot {
  std::array<bool, kKeyCount> held{};
  std::array<bool, kKeyCount> pressed{};
  float pointer_x = 0, pointer_y = 0;  // logical units (WindowDesc), from the top left
  uint32_t pointer_buttons = 0;        // bit 0 left, 1 middle, 2 right
  bool quit = false;                   // the window was closed or the app asked to quit
  bool focus_lost = false;             // the window lost focus this frame: pause the run clock
  bool focus_gained = false;           // it came back: resume
  bool resized = false;                // the pixel size changed: reconfigure the surface
  int width_px = 0, height_px = 0;     // the drawable size in pixels, after this frame's events

  bool down(Key k) const { return held[static_cast<uint8_t>(k)]; }
  bool tapped(Key k) const { return pressed[static_cast<uint8_t>(k)]; }
  // The first of `letters` ('a' to 'z', '1' to '9') whose key went down this frame, by its HID
  // usage (a page's own keys, ui::MenuInput::letter); 0 when none did.
  char tapped_letter(std::string_view letters) const {
    for (const char c : letters) {
      if (c >= 'a' && c <= 'z' && pressed[size_t{4} + static_cast<size_t>(c - 'a')]) return c;
      if (c >= '1' && c <= '9' && pressed[size_t{30} + static_cast<size_t>(c - '1')]) return c;
    }
    return 0;
  }
};

struct WindowDesc {
  std::string_view title = "gameengine2";
  int width = 1280;  // logical size; the pixel size may be larger on a high-density display
  int height = 720;
  bool resizable = true;
  // Never shown, raised or given the keys: a run that only draws and takes screenshots (the
  // drawing goes on as usual; what a screenshot copies is the frame drawn, not the screen).
  bool hidden = false;
};

// Whether this process can open a window (a display server, a desktop session). False in a
// container with no display: a test that needs a window skips.
bool display_available();

// THE APP'S ENTRY: a windowed game's `main` hands its body to `run_app`, which returns what the
// body returns. On iOS it starts the system's app first (UIKit) and runs the body inside it, which
// is the only way a window can open there; elsewhere it runs the body directly.
int run_app(int argc, char** argv, int (*body)(int argc, char** argv));

// How a window (not full screen) stands on the desktop: its border and title bar, kept above the
// others, resized by dragging its edges.
struct WindowStyle {
  bool border = true;
  bool on_top = false;
  bool resizable = true;
};

// Where a window (not full screen) stands and how big it is, in logical units: `width` and
// `height` 0 leave its size, `has_place` false leaves where it stands (`x`, `y` from the desktop's
// top left).
struct WindowPlace {
  int width = 0, height = 0;
  bool has_place = false;
  int x = 0, y = 0;
};

struct FullMode;

struct HdrDisplay;  // below: the display's HDR under a window

class Window {
 public:
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  NativeWindow native() const;
  // The drawable size in pixels (what a surface is configured to).
  void pixel_size(int& width, int& height) const;

  struct Impl;

 private:
  explicit Window(std::unique_ptr<Impl> impl);
  friend std::unique_ptr<Window> open_window(const WindowDesc& desc);
  friend void poll_input(Window& window, InputSnapshot& input);
  friend void poll_input(Window& window, InputSnapshot& input, Devices& devices,
                         input::Queue& queue);
  friend void set_relative_mouse(Window& window, bool on, bool raw);
  friend bool relative_mouse(const Window& window);
  friend bool set_pointer_shown(Window& window, bool shown);
  friend bool pointer_shown(const Window& window);
  friend bool set_pointer_picture(Window& window, const ui::PointerPicture& picture);
  friend bool pointer_has_picture(const Window& window);
  friend void pointer_in_window(const Window& window, float& x, float& y);
  friend bool has_focus(const Window& window);
  friend bool minimised(const Window& window);
  friend void set_text_input(Window& window, bool on);
  friend bool set_fullscreen(Window& window, bool on, int display, const FullMode* mode);
  friend bool set_window_style(Window& window, const WindowStyle& style);
  friend bool set_window_place(Window& window, const WindowPlace& place);
  friend bool pick_folder(Window& window, std::string_view title, std::string_view start);
  friend bool folder_picked(Window& window, std::string* path, std::string* error);
  friend double refresh_hz(const Window& window);
  friend int display_under(const Window& window);
  friend uint32_t displays_moved(const Window& window);
  friend void window_size(const Window& window, int& width, int& height);
  friend void set_swap_images(const Window& window, int images);
  friend HdrDisplay hdr_display(const Window& window);
  friend void set_layer_hdr(const Window& window, bool on);
  std::unique_ptr<Impl> impl_;
};

// Open a window. Returns nullptr after an agent-actionable error line when it cannot.
std::unique_ptr<Window> open_window(const WindowDesc& desc);

// A full-screen mode asked for: its size, and its refresh rate and colour depth (0: any).
struct FullMode {
  int width = 0, height = 0, hz = 0, bpp = 0;
};

// A display the desktop has, numbered from 1 in the platform's order, at its desktop mode's pixel
// size.
struct Display {
  int number = 0;
  std::string name;
  int width_px = 0, height_px = 0;
};
std::vector<Display> displays();

// The full-screen modes the primary display offers, each as `WxH@Hz` (pixels, whole hertz), largest
// first; empty with no display (headless).
std::vector<std::string> display_modes();

// Every display with its own mode and the full-screen modes it lists, in `displays()`'s order:
// what a menu's lists are made of (ui/screen_modes.hpp). Empty headless. Asked of the platform
// each time: ask again when `displays_moved` changes.
std::vector<ui::ScreenFacts> screens();
// The display the window stands on, from 1 (0 when the platform does not say).
int display_under(const Window& window);
// Counts up each time a display is plugged in, pulled out or changes its desktop mode, as
// `poll_input` reads it.
uint32_t displays_moved(const Window& window);
// The window's size in logical units (what `WindowPlace` sets).
void window_size(const Window& window, int& width, int& height);

// The window over the whole of a display or back to its windowed size. `mode` null (or one the
// display has nothing near) keeps the desktop's own mode: no mode change, the drawable at the
// display's pixel size; else the display's mode closest to it. `display` 0 is the one the window
// stands on, n the n-th of `displays()` (the window is moved there first). The pixel size changes a
// frame or more later, through `InputSnapshot::resized`. False after an agent-actionable error line
// when the platform refuses.
bool set_fullscreen(Window& window, bool on, int display = 0, const FullMode* mode = nullptr);

// Whether a full-screen window minimises (and the display goes back to the desktop's own mode)
// when another window takes the focus; a window that is not full screen is never minimised by it.
// Set at any time, read by the platform each time the focus is lost.
void set_minimize_on_focus_loss(bool on);

// The window's border, its place above the others and its edges, as `style` says. False after an
// agent-actionable error line when the platform refuses one of them (the rest still applied).
bool set_window_style(Window& window, const WindowStyle& style);

// The window resized and moved as `place` says. The pixel size follows a frame or more later,
// through `InputSnapshot::resized`. False after an agent-actionable error line when the platform
// refuses.
bool set_window_place(Window& window, const WindowPlace& place);

// THE DESKTOP'S FOLDER CHOOSER over `window`, titled `title` and opened at `start` (empty: where
// the desktop last was). It answers later, on a frame of its own: `folder_picked` is true once,
// when it closed, with the folder in `*path` ("" when the player cancelled) or why the desktop
// could not show one in `*error`. False when a chooser is already open.
bool pick_folder(Window& window, std::string_view title, std::string_view start = {});
bool folder_picked(Window& window, std::string* path, std::string* error);

// THE SYSTEM'S POINTER GIVEN A PICTURE over `window` (ui/pointer.hpp's `make_pointer`), or, for
// an empty one, its own arrow back. The system moves it, so it never lags the mouse whatever the
// frame rate, and it is over every page. Its larger sizes are used on a high-density screen, and
// it is as big as the screen's scale makes everything else (on X11, the screen it is set on).
// Whether it is shown is still `set_pointer_shown`'s (devices.hpp): a hidden pointer stays hidden
// and has the picture when it comes back. Call it when the choice changes, not every frame. False
// after an agent-actionable error line when the platform refuses the picture (the pointer before it
// stays). A screenshot of ours never holds it.
bool set_pointer_picture(Window& window, const ui::PointerPicture& picture);
bool pointer_has_picture(const Window& window);

// Read every pending event, once per frame on the main thread, into `input` (its `pressed`
// and per-frame flags are cleared first; `held` carries over).
void poll_input(Window& window, InputSnapshot& input);

// A monotonic clock, ns. For the frame's delta only: the simulation never sees it.
uint64_t now_ns();

// Wait until `now_ns()` reaches `deadline_ns` (at once when it has): the OS's sleep for most of
// it, then a short spin, so a frame cap lands within tens of microseconds, not a timer tick.
void wait_until_ns(uint64_t deadline_ns);

// THE DISPLAY'S REFRESH under the window, Hz (120 on a ProMotion panel, 60 on most), or 0 when
// the platform does not say. It changes when the window moves to another display: read it each
// frame (it is a cached lookup).
double refresh_hz(const Window& window);

// How many images the window's swap chain may hold, 2 or 3 (clamped): one on the display and one
// drawn is the least lag at vsync; a third lets a slow frame queue instead of missing a refresh.
// Apple's Metal layer takes it (its own default is 3); elsewhere the GPU's present mode decides
// and this does nothing. Call it after every surface configure; `pace` (platform/pacing.hpp)
// calls it again when the window moves to a display on the other side of kThreeImagesHz.
// The count taken is `swap_images_at(images, refresh_hz(window))`.
void set_swap_images(const Window& window, int images);

// THE DISPLAY'S HDR under the window (M105b), as the platform reports it; read it each frame or on
// a change (it moves with the window and, on a Mac, with the screen's brightness):
// - `on`: the display shows values past SDR white (an HDR or EDR display with HDR on);
// - `headroom`: the brightest value it shows over SDR white (1 on an SDR display; up to 16 on an
//   XDR panel at low brightness);
// - `sdr_white`: SDR white in the swap chain's linear units (1 on a Mac's extended linear sRGB;
//   Windows' scRGB counts 80 nits as 1, so a desktop's 200-nit white is 2.5).
struct HdrDisplay {
  bool on = false;
  double headroom = 1;
  double sdr_white = 1;
};
HdrDisplay hdr_display(const Window& window);

// Ask the window's layer for values past SDR white (or back to SDR): on Apple, the Metal layer in
// extended linear sRGB with extended dynamic range wanted, for a 16-bit float swap chain to show
// them. Elsewhere it does nothing: Windows reads a 16-bit float swap chain as scRGB by itself.
void set_layer_hdr(const Window& window, bool on);

// A display this fast or faster always gets three images. At 120 Hz a refresh is 8.3 ms, less
// than a frame's CPU and GPU time end to end on a laptop GPU (measured 12 ms on an M3 Max at
// r_quality 4): with two images the next frame's acquire waits for the display to let one go,
// a whole refresh, so frames came at 1 and 2 refreshes in turn (77-99 fps, hitches every second).
// With three, the CPU builds a frame while the GPU draws the last: a steady 120 fps, no hitches
// (M6a's Mac run, 2026-12-01). The frame gate (gpu/frame_gate.hpp) still bounds the GPU frames
// queued when a frame reads its input at the frame latency.
inline constexpr double kThreeImagesHz = 119;
inline int swap_images_at(int images, double refresh_hz) {
  const int asked = images <= 2 ? 2 : 3;
  return refresh_hz >= kThreeImagesHz ? 3 : asked;
}

// The player's own directory for what a game keeps between sessions (the bindings file, the
// runs), made when missing and ending in a separator: the platform's per-user place for an app's
// data under `org` and `app`. Empty when there is none (then a game keeps nothing, or asks for a
// path).
std::string prefs_dir(std::string_view org, std::string_view app);

// The folder the running executable is in (on Apple, an app bundle's `Contents/MacOS` or its
// resources), ending in a separator; empty when the platform cannot say. A game placed in a
// folder of its content finds it from here when it was started elsewhere (a double click).
std::string app_dir();

}  // namespace ge::platform
