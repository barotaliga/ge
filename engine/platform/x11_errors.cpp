// Errors of the X server, defined: the handler, put in through the X library SDL has loaded, so
// the game links nothing more.
//
// ge:summary The X error handler, set through the X library SDL loads
// ge:keywords x11 x-error error-handler xlib libx11 badwindow once-a-kind
// ge:skill platform
// ge:test tests/platform_x11_errors_test.cpp
#include "platform/x11_errors.hpp"

#if defined(__linux__) && !defined(__ANDROID__) && __has_include(<X11/Xlib.h>)

#include <SDL3/SDL.h>
#include <X11/Xlib.h>

#include <mutex>
#include <set>
#include <string>
#include <tuple>

#include "core/output.hpp"

namespace ge::platform {

namespace {

using SetHandler = XErrorHandler (*)(XErrorHandler);
using ErrorText = int (*)(Display*, int, char*, int);
ErrorText g_error_text = nullptr;

// Runs inside the X library with its lock held: it may make no request, only format and log.
int on_x_error(Display* display, XErrorEvent* e) {
  static std::mutex m;
  static std::set<std::tuple<int, int, int>> said;
  const std::lock_guard<std::mutex> hold(m);
  if (!said.emplace(e->error_code, e->request_code, e->minor_code).second) return 0;
  char text[128] = "";
  if (g_error_text != nullptr) g_error_text(display, e->error_code, text, sizeof text);
  core::output::warn("platform: the X server refused a request (" + std::string(text) +
                     ", request " + std::to_string(e->request_code) + "." +
                     std::to_string(e->minor_code) +
                     "); the game goes on, and more of the same are not logged. One after a copy "
                     "is another program closing before it took the text; skill: platform.");
  return 0;
}

}  // namespace

void log_x11_errors() {
  // Kept loaded: the handler outlives every window.
  static SDL_SharedObject* const x11 = SDL_LoadObject("libX11.so.6");
  if (x11 == nullptr) return;
  g_error_text = reinterpret_cast<ErrorText>(SDL_LoadFunction(x11, "XGetErrorText"));
  if (const auto set = reinterpret_cast<SetHandler>(SDL_LoadFunction(x11, "XSetErrorHandler")))
    set(on_x_error);
}

}  // namespace ge::platform

#else

namespace ge::platform {
void log_x11_errors() {}
}  // namespace ge::platform

#endif
