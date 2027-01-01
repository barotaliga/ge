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
// WHERE IT COMES BACK once the look lets go of the mouse (a menu, another program, the game
// closed) is `pointer_home`: where it was when the look took it, and never at an edge. Left to the
// system layer it comes back where the look's motion has carried it, a corner more often than not,
// and a corner can lock the screen (macOS's hot corners).
//
// ge:summary When the system's mouse pointer is hidden or given back, and where it comes back
// ge:keywords pointer cursor hide hidden arrow macos menu focus full-screen alt-tab follow_pointer
// ge:keywords pointer-home hot-corner screen-corner quit relative-mouse
// ge:skill platform input
// ge:test tests/platform_pointer_hide_test.cpp
#pragma once

#include <cstdint>
#include <limits>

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

// A place on the screens, or in a window from its top left corner; not a number: not known.
struct PointerPlace {
  float x = std::numeric_limits<float>::quiet_NaN();
  float y = std::numeric_limits<float>::quiet_NaN();
};

// Nearer an edge than this is no place to come back to.
inline constexpr float kPointerEdge = 8;

// Where the pointer comes back in a window of this size: where it was (in the window as it stands
// now), or the middle when that is outside, at an edge or not known.
inline PointerPlace pointer_home(const PointerPlace& was, int width, int height) {
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const bool fits = was.x >= kPointerEdge && was.y >= kPointerEdge && was.x < w - kPointerEdge &&
                    was.y < h - kPointerEdge;
  return fits ? was : PointerPlace{w / 2, h / 2};
}

}  // namespace ge::platform
