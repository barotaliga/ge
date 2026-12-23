// Errors of the X server, kept from ending the game. The X library answers any refused request by
// ending the process, and some are nobody's fault here: another program asks for the clipboard and
// closes its window before the answer reaches it. Once a window is open on X11 each such error is
// logged, once a kind, and the game goes on. A lost connection to the server still ends it.
//
// ge:summary X11 only: a refused X request is logged once a kind instead of ending the process
// ge:keywords x11 x-error badwindow clipboard error-handler xlib crash linux log_x11_errors
// ge:skill platform
// ge:test tests/platform_x11_errors_test.cpp
#pragma once

namespace ge::platform {

// From here on the process logs X errors. Called when the video subsystem has started on X11 (SDL
// puts its own handler in as it starts, so it is called after each start); does nothing where the
// platform has no X11.
void log_x11_errors();

}  // namespace ge::platform
