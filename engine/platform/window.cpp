// The window over SDL3: the video subsystem's lifetime, the native handles by video driver,
// and the event pump. This file and nothing else includes SDL.
//
// ge:summary The window, input and clock implemented on SDL3 (the only file including SDL)
// ge:keywords sdl sdl3 video-driver event-pump scancode x11 wayland cocoa metal-view win32
// ge:skill platform
// ge:test tests/platform_window_test.cpp
#include "platform/window.hpp"

#include <SDL3/SDL.h>
// SDL_RunApp alone: this file defines no main (SDL_MAIN_HANDLED keeps SDL's own out of it).
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include "platform/devices_sdl.hpp"
#include "platform/pointer_hide.hpp"
#include "platform/raw_mouse.hpp"
#include "platform/x11_errors.hpp"

#if defined(__APPLE__)
#include <CoreGraphics/CGColorSpace.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include "core/output.hpp"
#include "prof/zones.hpp"
#include "ui/pointer.hpp"
#include "ui/screen_modes.hpp"

namespace ge::platform {

namespace out = core::output;

// The folder chooser's answer: SDL may call back on a thread of its own.
struct FolderPick {
  std::mutex mutex;
  bool open = false, answered = false;
  std::string path, error;
};

// What was asked of the pointer, and whether we hold it hidden outright (pointer_hide.hpp).
struct PointerHold {
  bool unwanted = false;
  bool hidden = false;
  PointerPlace was;  // where it was on the screens when the look took the mouse
};

struct Window::Impl {
  SDL_Window* window = nullptr;
  SDL_MetalView metal_view = nullptr;
  FolderPick pick;
  PointerHold pointer;
  uint32_t displays_moved = 0;
  SDL_Cursor* picture = nullptr;  // the pointer's own picture; null: the system's arrow
};

namespace {

// The image as a surface that holds its own pixels: some platforms draw the pointer from it long
// after.
SDL_Surface* surface_of(const ui::Image& image) {
  SDL_Surface* s = SDL_CreateSurface(image.width, image.height, SDL_PIXELFORMAT_ARGB8888);
  if (s == nullptr) return nullptr;
  SDL_ConvertPixels(image.width, image.height, SDL_PIXELFORMAT_RGBA32, image.rgba.data(),
                    image.width * 4, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
  return s;
}

// Which of the picture's sizes is handed over as the plain one: the first, whose larger copies the
// platform picks from by itself; on X11, which takes one size and never scales it, the one nearest
// the screen's scale.
size_t plain_size(SDL_Window* window, const ui::PointerPicture& picture) {
  const char* driver = SDL_GetCurrentVideoDriver();
  if (driver == nullptr || std::strcmp(driver, "x11") != 0) return 0;
  return picture.nearest(static_cast<double>(SDL_GetWindowDisplayScale(window)));
}

SDL_Cursor* cursor_of(SDL_Window* window, const ui::PointerPicture& picture) {
  const size_t plain = plain_size(window, picture);
  const ui::PointerSize& first = picture.sizes[plain];
  SDL_Surface* base = surface_of(first.image);
  if (base == nullptr) return nullptr;
  for (size_t i = plain + 1; i < picture.sizes.size(); ++i) {
    const ui::PointerSize& size = picture.sizes[i];
    SDL_Surface* larger = surface_of(size.image);
    if (larger == nullptr) continue;
    // Windows draws the size it picks with that size's own hot spot.
    const SDL_PropertiesID own = SDL_GetSurfaceProperties(larger);
    SDL_SetNumberProperty(own, SDL_PROP_SURFACE_HOTSPOT_X_NUMBER, size.hot_x);
    SDL_SetNumberProperty(own, SDL_PROP_SURFACE_HOTSPOT_Y_NUMBER, size.hot_y);
    SDL_AddSurfaceAlternateImage(base, larger);  // keeps its own hold on it
    SDL_DestroySurface(larger);
  }
  // On Windows the pointer takes the screen's scale only when asked to.
  SDL_SetHint(SDL_HINT_MOUSE_DPI_SCALE_CURSORS, "1");
  SDL_Cursor* cursor = SDL_CreateColorCursor(base, first.hot_x, first.hot_y);
  SDL_DestroySurface(base);
  return cursor;
}

// The pointer's place on the screens, asked of the system: it may never have moved since the window
// opened under it.
PointerPlace pointer_on_screen() {
  PointerPlace at;
  SDL_GetGlobalMouseState(&at.x, &at.y);
  return at;
}

// A place on the screens as one in the window where it stands now; outside the window's own area
// (the title bar too), the place is outside.
PointerPlace place_in(SDL_Window* window, const PointerPlace& on_screen) {
  int left = 0, top = 0;
  if (!SDL_GetWindowPosition(window, &left, &top)) return {};
  return {on_screen.x - static_cast<float>(left), on_screen.y - static_cast<float>(top)};
}

// While the look holds the mouse, SDL adds its motion up into the place it will put the pointer
// back at (from 0,0 when it never saw the pointer move). Warping then moves no pointer and sends
// no motion: it only sets that place. Every pump, since SDL lets go by itself when another program
// comes to the front, and the window may have moved or covered the screen since the look began.
void keep_pointer_home(SDL_Window* window, const PointerHold& hold) {
  if (!SDL_GetWindowRelativeMouseMode(window) || SDL_GetKeyboardFocus() != window) return;
  int width = 0, height = 0;
  if (!SDL_GetWindowSize(window, &width, &height)) return;
  const PointerPlace home = pointer_home(place_in(window, hold.was), width, height);
  SDL_WarpMouseInWindow(window, home.x, home.y);
}

#if defined(__APPLE__)
id shared_app() {
  using SharedApp = id (*)(id, SEL);
  return reinterpret_cast<SharedApp>(objc_msgSend)(
      reinterpret_cast<id>(objc_getClass("NSApplication")), sel_registerName("sharedApplication"));
}

// NSCursor's `hide` and `unhide`, which count: each hide is paid back by one unhide.
void tell_cursor(const char* what) {
  using Tell = void (*)(id, SEL);
  reinterpret_cast<Tell>(objc_msgSend)(reinterpret_cast<id>(objc_getClass("NSCursor")),
                                       sel_registerName(what));
}

bool app_active() {
  using IsActive = BOOL (*)(id, SEL);
  const id app = shared_app();
  return app != nullptr &&
         reinterpret_cast<IsActive>(objc_msgSend)(app, sel_registerName("isActive")) != 0;
}

// Over the window's own area.
bool pointer_over(SDL_Window* window) {
  int width = 0, height = 0;
  if (!SDL_GetWindowSize(window, &width, &height)) return false;
  const PointerPlace at = place_in(window, pointer_on_screen());
  return at.x >= 0 && at.y >= 0 && at.x < static_cast<float>(width) &&
         at.y < static_cast<float>(height);
}

void keep_pointer_hidden(SDL_Window* window, PointerHold& hold, bool shaken) {
  if (!hold.unwanted && !hold.hidden) return;
  const PointerFacts now{
      .unwanted = hold.unwanted,
      .in_front = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0 && app_active(),
      .over = pointer_over(window),
      .relative = SDL_GetWindowRelativeMouseMode(window),
      .shaken = shaken};
  const PointerStep step = follow_pointer(hold.hidden, now);
  if (step == PointerStep::give_back || step == PointerStep::hide_anew) tell_cursor("unhide");
  if (step == PointerStep::hide || step == PointerStep::hide_anew) tell_cursor("hide");
}
#else
void keep_pointer_hidden(SDL_Window*, PointerHold&, bool) {}  // SDL_HideCursor holds elsewhere
#endif

}  // namespace

int run_app(int argc, char** argv, int (*body)(int argc, char** argv)) {
  return SDL_RunApp(argc, argv, body, nullptr);
}

bool display_available() {
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return false;
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  return true;
}

Window::Window(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Window::~Window() {
  impl_->pointer.unwanted = false;
  if (impl_->window) set_relative_mouse(*this, false);  // closed in the middle of a game
  if (impl_->window) keep_pointer_hidden(impl_->window, impl_->pointer, false);
  if (impl_->picture) SDL_DestroyCursor(impl_->picture);  // the arrow comes back by itself
  if (impl_->metal_view) SDL_Metal_DestroyView(impl_->metal_view);
  if (impl_->window) SDL_DestroyWindow(impl_->window);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

std::unique_ptr<Window> open_window(const WindowDesc& desc) {
  // The click that brings the window to the front is also a click in it (a menu row pressed), not
  // spent on the focus alone.
  SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    out::error(std::string("platform: no display to open a window on (") + SDL_GetError() +
               "). A headless test or lab must not open one; for a window in a container run "
               "under a virtual display (xvfb-run -a <cmd>); skill: platform.");
    return nullptr;
  }
  if (const char* driver = SDL_GetCurrentVideoDriver();
      driver != nullptr && std::strcmp(driver, "x11") == 0)
    log_x11_errors();
  SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (desc.resizable) flags |= SDL_WINDOW_RESIZABLE;
  if (desc.hidden) flags |= SDL_WINDOW_HIDDEN;
#if defined(__APPLE__)
  flags |= SDL_WINDOW_METAL;
#endif
  const std::string title(desc.title);
  auto impl = std::make_unique<Window::Impl>();
  impl->window = SDL_CreateWindow(title.c_str(), desc.width, desc.height, flags);
  if (!impl->window) {
    out::error(std::string("platform: SDL_CreateWindow failed (") + SDL_GetError() +
               "); skill: platform.");
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return nullptr;
  }
#if defined(__APPLE__)
  impl->metal_view = SDL_Metal_CreateView(impl->window);
#endif
  // In front with the keyboard: a game started from a terminal otherwise leaves the keys there. On
  // macOS a process started from a terminal is not the active app, and a window raised in an app
  // that is not active stays behind without the keys (its title greyed until clicked away and
  // back): the app is made the active one first.
#if defined(__APPLE__)
  if (!desc.hidden) {
    using Activate = void (*)(id, SEL, BOOL);
    const id app = shared_app();
    if (app != nullptr)
      reinterpret_cast<Activate>(objc_msgSend)(app, sel_registerName("activateIgnoringOtherApps:"),
                                               YES);
  }
#endif
  if (!desc.hidden) SDL_RaiseWindow(impl->window);
  return std::unique_ptr<Window>(new Window(std::move(impl)));
}

NativeWindow Window::native() const {
  NativeWindow n;
  const SDL_PropertiesID props = SDL_GetWindowProperties(impl_->window);
  const std::string driver = SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "";
  if (impl_->metal_view) {
    n.kind = NativeWindow::Kind::metal;
    n.metal_layer = SDL_Metal_GetLayer(impl_->metal_view);
  } else if (driver == "x11") {
    n.kind = NativeWindow::Kind::x11;
    n.display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
    n.x11_window =
        static_cast<uint64_t>(SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
  } else if (driver == "wayland") {
    n.kind = NativeWindow::Kind::wayland;
    n.display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
    n.surface = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
  } else if (driver == "windows") {
    n.kind = NativeWindow::Kind::win32;
    n.surface = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    n.instance = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr);
  } else {
    out::error("platform: the video driver '" + driver +
               "' has no surface handles the GPU knows; add its case to Window::native and to "
               "engine/gpu/surface.cpp; skill: platform.");
  }
  return n;
}

void Window::pixel_size(int& width, int& height) const {
  if (!SDL_GetWindowSizeInPixels(impl_->window, &width, &height)) width = height = 0;
}

namespace {

// Whether what came may have brought a hidden pointer back (pointer_hide.hpp).
bool pump(Window& window, InputSnapshot& in, Devices* devices, input::Queue* queue,
          uint32_t& displays_moved) {
  in.pressed.fill(false);
  in.quit = in.focus_lost = in.focus_gained = in.resized = false;
  if (devices) {
    devices_begin(*devices, *queue);
    devices_raw_begin(*devices, relative_mouse(window));
    SDL_UpdateJoysticks();
  }
  bool shaken = false;
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (devices) devices_event(*devices, e, *queue);
    switch (e.type) {
      case SDL_EVENT_QUIT:
      case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        in.quit = true;
        break;
      case SDL_EVENT_KEY_DOWN:
        if (e.key.scancode < kKeyCount) {
          if (!e.key.repeat) in.pressed[e.key.scancode] = true;
          in.held[e.key.scancode] = true;
        }
        break;
      case SDL_EVENT_KEY_UP:
        if (e.key.scancode < kKeyCount) in.held[e.key.scancode] = false;
        break;
      case SDL_EVENT_MOUSE_MOTION:
        in.pointer_x = e.motion.x;
        in.pointer_y = e.motion.y;
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
      case SDL_EVENT_MOUSE_BUTTON_UP: {
        const uint32_t bit = e.button.button == SDL_BUTTON_LEFT     ? 1u
                             : e.button.button == SDL_BUTTON_MIDDLE ? 2u
                             : e.button.button == SDL_BUTTON_RIGHT  ? 4u
                                                                    : 0u;
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
          in.pointer_buttons |= bit;
        } else {
          in.pointer_buttons &= ~bit;
        }
        break;
      }
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        in.focus_lost = true;
        break;
      case SDL_EVENT_WINDOW_FOCUS_GAINED:
        in.focus_gained = true;
        shaken = true;
        break;
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        in.resized = true;
        shaken = true;
        break;
      case SDL_EVENT_WINDOW_SHOWN:
      case SDL_EVENT_WINDOW_RESTORED:
      case SDL_EVENT_WINDOW_MOUSE_ENTER:
      case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
      case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        shaken = true;
        break;
      case SDL_EVENT_DISPLAY_ADDED:
      case SDL_EVENT_DISPLAY_REMOVED:
      case SDL_EVENT_DISPLAY_DESKTOP_MODE_CHANGED:
        ++displays_moved;
        break;
      default:
        break;
    }
  }
  if (devices) devices_end(*devices, *queue);
  window.pixel_size(in.width_px, in.height_px);
  if (queue) queue->read_ns = SDL_GetTicksNS();  // the events' clock, for their ages
  return shaken;
}

}  // namespace

void poll_input(Window& window, InputSnapshot& in) {
  const bool shaken = pump(window, in, nullptr, nullptr, window.impl_->displays_moved);
  keep_pointer_home(window.impl_->window, window.impl_->pointer);
  keep_pointer_hidden(window.impl_->window, window.impl_->pointer, shaken);
}

void poll_input(Window& window, InputSnapshot& in, Devices& devices, input::Queue& queue) {
  GE_ZONE("input");
  const bool shaken = pump(window, in, &devices, &queue, window.impl_->displays_moved);
  keep_pointer_home(window.impl_->window, window.impl_->pointer);
  keep_pointer_hidden(window.impl_->window, window.impl_->pointer, shaken);
}

void set_relative_mouse(Window& window, bool on, bool raw) {
  SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, raw ? "0" : "1");
  // Raw counts from the raw feed where the window's own are accelerated (macOS).
  raw_mouse_feed().want(on && raw);
  // Grabbed too: the pointer kept inside the window, so even while the OS holds relative mode back
  // (the window not yet given the keys) it never reaches a screen corner (macOS's hot corners).
  SDL_Window* w = window.impl_->window;
  PointerHold& hold = window.impl_->pointer;
  if (on && !SDL_GetWindowRelativeMouseMode(w)) hold.was = pointer_on_screen();
  if (!on) keep_pointer_home(w, hold);
  SDL_SetWindowMouseGrab(w, on);
  SDL_SetWindowRelativeMouseMode(w, on);
  if (on) keep_pointer_home(w, hold);
}

bool has_focus(const Window& window) {
  return (SDL_GetWindowFlags(window.impl_->window) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

bool minimised(const Window& window) {
  return (SDL_GetWindowFlags(window.impl_->window) & SDL_WINDOW_MINIMIZED) != 0;
}

bool relative_mouse(const Window& window) {
  return SDL_GetWindowRelativeMouseMode(window.impl_->window);
}

bool set_pointer_shown(Window& window, bool shown) {
  if (window.impl_ == nullptr || window.impl_->window == nullptr) return false;
  // The pointer's visibility is one setting for the whole program in SDL; a game has one window.
  window.impl_->pointer.unwanted = !shown;
  const bool done = shown ? SDL_ShowCursor() : SDL_HideCursor();
  keep_pointer_hidden(window.impl_->window, window.impl_->pointer, false);
  return done;
}

bool pointer_shown(const Window& window) {
  if (window.impl_ == nullptr || window.impl_->window == nullptr) return false;
  return SDL_CursorVisible();
}

void pointer_in_window(const Window& window, float& x, float& y) {
  const PointerPlace at = place_in(window.impl_->window, pointer_on_screen());
  x = at.x, y = at.y;
}

bool set_pointer_picture(Window& window, const ui::PointerPicture& picture) {
  if (window.impl_ == nullptr || window.impl_->window == nullptr) return false;
  SDL_Cursor* made = nullptr;
  if (!picture.empty()) {
    made = cursor_of(window.impl_->window, picture);
    if (made == nullptr || !SDL_SetCursor(made)) {
      out::error(std::string("platform: the mouse pointer's picture was refused (") +
                 SDL_GetError() + "); next: make it with ui::make_pointer, at most " +
                 std::to_string(ui::kMaxPointerSize) + " px, or leave the system's arrow");
      if (made != nullptr) SDL_DestroyCursor(made);
      return false;
    }
  }
  // Freeing the one in use puts the system's arrow back.
  if (window.impl_->picture != nullptr) SDL_DestroyCursor(window.impl_->picture);
  window.impl_->picture = made;
  return true;
}

bool pointer_has_picture(const Window& window) {
  return window.impl_ != nullptr && window.impl_->picture != nullptr;
}

std::string clipboard_text() {
  char* text = SDL_GetClipboardText();  // "" (never null) when it holds no text
  std::string out = text != nullptr ? text : "";
  SDL_free(text);
  return out;
}

bool set_clipboard_text(std::string_view text) {
  if (SDL_WasInit(SDL_INIT_VIDEO) == 0) return false;  // no window owns a clipboard here
  if (!SDL_SetClipboardText(std::string(text).c_str())) {
    out::warn(std::string("platform: the text was not put on the clipboard (") + SDL_GetError() +
              "); skill: platform.");
    return false;
  }
  return true;
}

namespace {

// What the clipboard offers while it holds a picture: SDL asks for each type when a paste reads it.
struct ClipboardPicture {
  std::vector<uint8_t> png;
  std::string text;
};
const void* clipboard_data(void* user, const char* mime, size_t* size) {
  const auto* c = static_cast<const ClipboardPicture*>(user);
  if (std::strcmp(mime, "image/png") == 0) {
    *size = c->png.size();
    return c->png.data();
  }
  if (std::strncmp(mime, "text/plain", 10) == 0 && !c->text.empty()) {
    *size = c->text.size();
    return c->text.data();
  }
  *size = 0;
  return nullptr;
}

void clipboard_cleanup(void* user) { delete static_cast<ClipboardPicture*>(user); }

}  // namespace

bool set_clipboard_png(std::span<const uint8_t> png, const std::string& text, std::string* why) {
  if (png.empty() || SDL_WasInit(SDL_INIT_VIDEO) == 0) {
    if (why != nullptr) *why = "there is no window to put the picture on the clipboard from";
    return false;
  }
  auto* c = new ClipboardPicture{{png.begin(), png.end()}, text};
  const char* types[] = {"image/png", "text/plain;charset=utf-8", "text/plain"};
  const size_t n = text.empty() ? 1 : 3;
  // SDL owns `c` from here (video is up): its cleanup runs when the clipboard changes.
  if (!SDL_SetClipboardData(clipboard_data, clipboard_cleanup, c, types, n)) {
    if (why != nullptr)
      *why = std::string("the picture was not put on the clipboard (") + SDL_GetError() + ")";
    return false;
  }
  return true;
}

void set_text_input(Window& window, bool on) {
  if (on) {
    SDL_StartTextInput(window.impl_->window);
  } else {
    SDL_StopTextInput(window.impl_->window);
  }
}

bool pick_folder(Window& window, std::string_view title, std::string_view start) {
  FolderPick& pick = window.impl_->pick;
  {
    const std::lock_guard<std::mutex> lock(pick.mutex);
    if (pick.open) return false;
    pick.open = true;
    pick.answered = false;
    pick.path.clear();
    pick.error.clear();
  }
  const auto answer = [](void* user, const char* const* list, int) {
    auto* p = static_cast<FolderPick*>(user);
    const std::lock_guard<std::mutex> lock(p->mutex);
    if (list == nullptr)
      p->error =
          std::string("the desktop could not show a folder chooser (") + SDL_GetError() + ")";
    else if (list[0] != nullptr)
      p->path = list[0];
    p->answered = true;
  };
  const std::string t(title), at(start);
  const SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window.impl_->window);
  SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, t.c_str());
  if (!at.empty()) SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_LOCATION_STRING, at.c_str());
  SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER, answer, &pick, props);
  SDL_DestroyProperties(props);
  return true;
}

bool folder_picked(Window& window, std::string* path, std::string* error) {
  FolderPick& pick = window.impl_->pick;
  const std::lock_guard<std::mutex> lock(pick.mutex);
  if (!pick.answered) return false;
  *path = pick.path;
  *error = pick.error;
  pick.open = pick.answered = false;
  return true;
}

std::vector<Display> displays() {
  std::vector<Display> out;
  // Held for the call (SDL counts each hold), so the list is there before a window opens: a `+`
  // word on the command line asks before the client's window exists.
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return out;
  int count = 0;
  SDL_DisplayID* ids = SDL_GetDisplays(&count);
  for (int i = 0; ids != nullptr && i < count; ++i) {
    Display d;
    d.number = i + 1;
    const char* name = SDL_GetDisplayName(ids[i]);
    d.name = name != nullptr ? name : "";
    if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(ids[i])) {
      d.width_px = int(double(mode->w) * double(mode->pixel_density));
      d.height_px = int(double(mode->h) * double(mode->pixel_density));
    }
    out.push_back(d);
  }
  SDL_free(ids);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  return out;
}

void set_minimize_on_focus_loss(bool on) {
  SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, on ? "1" : "0");
}

bool set_window_style(Window& window, const WindowStyle& style) {
  SDL_Window* w = window.impl_->window;
  const bool ok = SDL_SetWindowBordered(w, style.border) &&
                  SDL_SetWindowAlwaysOnTop(w, style.on_top) &&
                  SDL_SetWindowResizable(w, style.resizable);
  if (!ok)
    out::error(
        std::string("platform: the window's border, place on top or edges could not be set (") +
        SDL_GetError() + "); the window keeps what it took; skill: platform.");
  return ok;
}

bool set_window_place(Window& window, const WindowPlace& place) {
  SDL_Window* w = window.impl_->window;
  bool ok = true;
  if (place.width > 0 && place.height > 0) ok = SDL_SetWindowSize(w, place.width, place.height);
  if (place.has_place) ok = SDL_SetWindowPosition(w, place.x, place.y) && ok;
  if (!ok)
    out::error(std::string("platform: the window's size or place could not be set (") +
               SDL_GetError() + "); the window keeps what it had; skill: platform.");
  return ok;
}

namespace {

// A mode by its pixels, whatever the platform counts in (a Mac's sizes are points, two pixels
// each on most of its screens), and by whole hertz: 59.94 is asked for, and shown, as 60.
ui::ScreenMode screen_mode(const SDL_DisplayMode& m) {
  const auto pixels = [&m](int n) {
    return static_cast<int>(std::lround(static_cast<double>(n) * double(m.pixel_density)));
  };
  return {pixels(m.w), pixels(m.h), static_cast<int>(std::lround(m.refresh_rate))};
}

// The display's full-screen modes, each once.
std::vector<ui::ScreenMode> modes_of(SDL_DisplayID id) {
  std::vector<ui::ScreenMode> out;
  int count = 0;
  SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(id, &count);
  if (modes == nullptr) return out;
  for (int i = 0; i < count; i++) {
    const ui::ScreenMode one = screen_mode(*modes[i]);
    if (std::find(out.begin(), out.end(), one) == out.end()) out.push_back(one);
  }
  SDL_free(reinterpret_cast<void*>(modes));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
  return out;
}

// The display's mode of exactly the size asked for, its rate the nearest (`hz` 0: to the
// desktop's); of two the same, the one the platform lists first.
bool exact_mode(SDL_DisplayID id, const FullMode& want, SDL_DisplayMode& out) {
  const SDL_DisplayMode* own = SDL_GetDesktopDisplayMode(id);
  const int hz = want.hz > 0 ? want.hz : own != nullptr ? screen_mode(*own).hz : 60;
  int count = 0, best = -1;
  SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(id, &count);
  for (int i = 0; modes != nullptr && i < count; i++) {
    const ui::ScreenMode m = screen_mode(*modes[i]);
    if (m.width != want.width || m.height != want.height) continue;
    const int miss = std::abs(m.hz - hz);
    if (best >= 0 && miss >= best) continue;
    best = miss;
    out = *modes[i];
  }
  SDL_free(reinterpret_cast<void*>(modes));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
  return best >= 0;
}

}  // namespace

std::vector<std::string> display_modes() {
  std::vector<std::string> out;
  for (const ui::ScreenMode& m : modes_of(SDL_GetPrimaryDisplay()))
    out.push_back(std::to_string(m.width) + "x" + std::to_string(m.height) + "@" +
                  std::to_string(m.hz));
  return out;
}

std::vector<ui::ScreenFacts> screens() {
  std::vector<ui::ScreenFacts> out;
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return out;  // held for the call, as `displays`
  int count = 0;
  SDL_DisplayID* ids = SDL_GetDisplays(&count);
  for (int i = 0; ids != nullptr && i < count; ++i) {
    ui::ScreenFacts& s = out.emplace_back();
    const char* name = SDL_GetDisplayName(ids[i]);
    s.name = name != nullptr ? name : "";
    if (const SDL_DisplayMode* own = SDL_GetDesktopDisplayMode(ids[i])) {
      s.own = screen_mode(*own);
      s.desk_width = own->w, s.desk_height = own->h;
    }
    s.modes = modes_of(ids[i]);
  }
  SDL_free(ids);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  return out;
}

int display_under(const Window& window) {
  const SDL_DisplayID under = SDL_GetDisplayForWindow(window.impl_->window);
  int count = 0, number = 0;
  SDL_DisplayID* ids = SDL_GetDisplays(&count);
  for (int i = 0; ids != nullptr && i < count; ++i)
    if (ids[i] == under) number = i + 1;
  SDL_free(ids);
  return number;
}

uint32_t displays_moved(const Window& window) { return window.impl_->displays_moved; }

void window_size(const Window& window, int& width, int& height) {
  if (!SDL_GetWindowSize(window.impl_->window, &width, &height)) width = height = 0;
}

bool set_fullscreen(Window& window, bool on, int display, const FullMode* mode) {
  SDL_Window* w = window.impl_->window;
  if (on && display > 0) {
    // The window moved onto that display first: the fullscreen covers the display it stands on.
    int count = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&count);
    if (ids == nullptr || display > count) {
      SDL_free(ids);
      out::error("platform: there is no display " + std::to_string(display) + " (there are " +
                 std::to_string(count) +
                 "); fullscreen goes on the window's own display; pass a number the display list "
                 "names (vid_displays) or 0; skill: platform.");
    } else {
      const SDL_DisplayID id = ids[display - 1];
      SDL_free(ids);
      // A window in a mode of its display's own stays there: out of the mode before the move.
      if (SDL_GetWindowFullscreenMode(w) != nullptr && SDL_GetDisplayForWindow(w) != id) {
        SDL_SetWindowFullscreenMode(w, nullptr);
        SDL_SyncWindow(w);
      }
      SDL_SetWindowPosition(w, int(SDL_WINDOWPOS_CENTERED_DISPLAY(id)),
                            int(SDL_WINDOWPOS_CENTERED_DISPLAY(id)));
      SDL_SyncWindow(w);
    }
  }
  // A null mode is the borderless desktop fullscreen: the display keeps its mode; else the
  // display's mode closest to the one asked (a depth is not the platform's to choose).
  SDL_DisplayMode closest{};
  const SDL_DisplayMode* use = nullptr;
  const SDL_DisplayID under = SDL_GetDisplayForWindow(w);
  if (on && mode != nullptr &&
      (exact_mode(under, *mode, closest) ||
       SDL_GetClosestFullscreenDisplayMode(under, mode->width, mode->height,
                                           static_cast<float>(mode->hz), false, &closest)))
    use = &closest;
  if (!SDL_SetWindowFullscreenMode(w, use) || !SDL_SetWindowFullscreen(w, on)) {
    out::error(std::string("platform: the window could not go ") +
               (on ? "fullscreen" : "back to a window") + " (" + SDL_GetError() +
               "); the window stays as it was; skill: platform.");
    return false;
  }
  return true;
}

uint64_t now_ns() { return SDL_GetTicksNS(); }

void wait_until_ns(uint64_t deadline_ns) {
  const uint64_t now = SDL_GetTicksNS();
  if (deadline_ns > now) SDL_DelayPrecise(deadline_ns - now);
}

double refresh_hz(const Window& window) {
  const SDL_DisplayID id = SDL_GetDisplayForWindow(window.impl_->window);
  if (id == 0) return 0;
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(id);
  return mode != nullptr && mode->refresh_rate > 0 ? static_cast<double>(mode->refresh_rate) : 0;
}

HdrDisplay hdr_display(const Window& window) {
  HdrDisplay h;
  const SDL_PropertiesID props = SDL_GetWindowProperties(window.impl_->window);
  if (props == 0) return h;
  h.on = SDL_GetBooleanProperty(props, SDL_PROP_WINDOW_HDR_ENABLED_BOOLEAN, false);
  h.headroom = std::max(1.0, static_cast<double>(SDL_GetFloatProperty(
                                 props, SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1.0f)));
  h.sdr_white = std::max(1.0, static_cast<double>(SDL_GetFloatProperty(
                                  props, SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, 1.0f)));
  if (h.headroom <= 1.0) h.on = false;  // nothing past white to show
  return h;
}

void set_layer_hdr(const Window& window, bool on) {
#if defined(__APPLE__)
  if (window.impl_->metal_view == nullptr) return;
  void* layer = SDL_Metal_GetLayer(window.impl_->metal_view);
  if (layer == nullptr) return;
  // Through the Objective-C runtime, so this file stays C++: the layer's colour space (extended
  // linear sRGB: 1 is SDR white, above it the EDR range) and its wantsExtendedDynamicRangeContent.
  CGColorSpaceRef space =
      CGColorSpaceCreateWithName(on ? kCGColorSpaceExtendedLinearSRGB : kCGColorSpaceSRGB);
  using SetSpace = void (*)(void*, SEL, CGColorSpaceRef);
  reinterpret_cast<SetSpace>(objc_msgSend)(layer, sel_registerName("setColorspace:"), space);
  CGColorSpaceRelease(space);
  using SetBool = void (*)(void*, SEL, BOOL);
  reinterpret_cast<SetBool>(objc_msgSend)(
      layer, sel_registerName("setWantsExtendedDynamicRangeContent:"), on ? YES : NO);
#else
  (void)window;
  (void)on;
#endif
}

void set_swap_images(const Window& window, int images) {
#if defined(__APPLE__)
  if (window.impl_->metal_view == nullptr) return;
  void* layer = SDL_Metal_GetLayer(window.impl_->metal_view);
  if (layer == nullptr) return;
  // The layer's maximumDrawableCount (2 or 3), set through the Objective-C runtime so this file
  // stays C++.
  const auto count = static_cast<unsigned long>(swap_images_at(images, refresh_hz(window)));
  using SetCount = void (*)(void*, SEL, unsigned long);
  reinterpret_cast<SetCount>(objc_msgSend)(layer, sel_registerName("setMaximumDrawableCount:"),
                                           count);
#else
  (void)window;
  (void)images;
#endif
}

std::string prefs_dir(std::string_view org, std::string_view app) {
  char* path = SDL_GetPrefPath(std::string(org).c_str(), std::string(app).c_str());
  if (!path) return {};
  std::string dir = path;
  SDL_free(path);
  return dir;
}

std::string app_dir() {
  const char* path = SDL_GetBasePath();  // SDL owns it
  return path != nullptr ? std::string(path) : std::string();
}

}  // namespace ge::platform
