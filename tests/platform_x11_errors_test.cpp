// An error the X server sends (engine/platform/x11_errors.hpp) does not end the process: a window
// is open on X11, a request names a window that is gone, as the clipboard's answer to a program
// that has closed does, and the test is still running after it. Skips without an X display.
//
// ge:summary Test: a refused X request with a window open leaves the process running
// ge:keywords test x11 x-error badwindow clipboard error-handler
// ge:skill platform testing
#include "check.hpp"

#if defined(__linux__) && !defined(__ANDROID__) && __has_include(<X11/Xlib.h>)

#include <X11/Xlib.h>
#include <dlfcn.h>

#include "platform/window.hpp"

TEST(a_refused_x_request_does_not_end_the_game) {
  using ge::platform::NativeWindow;
  const auto window =
      ge::platform::display_available()
          ? ge::platform::open_window({.title = "x11_errors", .width = 64, .height = 64})
          : nullptr;
  if (!window || window->native().kind != NativeWindow::Kind::x11) {
    ge::test::skip("no X display to open a window on (xvfb-run -a provides one)");
    return;
  }
  void* x11 = dlopen("libX11.so.6", RTLD_NOW);
  CHECK(x11 != nullptr);
  if (x11 == nullptr) return;
  const auto map = reinterpret_cast<int (*)(Display*, ::Window)>(dlsym(x11, "XMapWindow"));
  const auto sync = reinterpret_cast<int (*)(Display*, int)>(dlsym(x11, "XSync"));
  auto* display = static_cast<Display*>(window->native().display);
  constexpr ::Window kGone = 0x1ffffff;  // no window has this id
  for (int i = 0; i < 2; i++) {
    map(display, kGone);
    sync(display, 0);
  }
  CHECK(true);  // still here: the X library's own handler ends the process
}

#else

TEST(a_refused_x_request_does_not_end_the_game) { ge::test::skip("no X11 on this platform"); }

#endif
