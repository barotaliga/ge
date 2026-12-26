// THE SYSTEM'S POINTER KEPT HIDDEN over a window that draws its own. Asking once is not enough on
// macOS: there a hidden pointer is an invisible picture laid over the window, and a program still
// coming to the front (its first frames, or a switch to full screen) has that picture set aside
// with everyone believing it is shown. So the pointer is also hidden outright for as long as it is
// this window's to hide, and hidden anew whenever the system may have brought it back.
//
// IT IS THE WINDOW'S while the program is the one in front, the window has the keyboard, the
// pointer is over it, and the look does not hold the mouse (that hides it by itself). Anywhere
// else, over the title bar or another program, it is given back at once.
//
// A pure function of a frame's facts; window.cpp does what it says, on macOS alone.
//
// ge:summary When the system's mouse pointer is hidden outright, given back or hidden anew
// ge:keywords pointer cursor hide hidden arrow macos menu focus full-screen alt-tab follow_pointer
// ge:skill platform input
// ge:test tests/platform_pointer_hide_test.cpp
#pragma once

#include <cstdint>

namespace ge::platform {

struct PointerFacts {
  bool unwanted = false;  // the game asked for it to be hidden
  bool in_front = false;  // the program is active and the window has the keyboard
  bool over = false;      // it is over the window's own area
  bool relative = false;  // the look holds the mouse
  bool shaken =
      false;  // focus gained, pointer entered, window shown, resized or full screen changed
};

enum class PointerStep : uint8_t { none, hide, give_back, hide_anew };

// The step for this frame, and `hidden` (whether we hold it hidden) updated to it.
inline PointerStep follow_pointer(bool& hidden, const PointerFacts& now) {
  const bool ours = now.unwanted && now.in_front && now.over && !now.relative;
  if (ours == hidden) return ours && now.shaken ? PointerStep::hide_anew : PointerStep::none;
  hidden = ours;
  return ours ? PointerStep::hide : PointerStep::give_back;
}

}  // namespace ge::platform
