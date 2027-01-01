// engine/platform/pointer_hide.hpp: the pointer hidden only while it is the window's, and anew when
// the system may have brought it back.
//
// ge:summary Test: when the system's pointer is hidden and given back, and where it comes back
// ge:keywords test pointer cursor hide focus full-screen alt-tab menu
// ge:skill testing platform
#include "platform/pointer_hide.hpp"

#include "check.hpp"

namespace {

using ge::platform::follow_pointer;
using ge::platform::pointer_home;
using ge::platform::PointerFacts;
using ge::platform::PointerPlace;
using ge::platform::PointerStep;

constexpr PointerFacts kMenu{.unwanted = true, .in_front = true, .over = true};

TEST(a_menu_up_before_the_program_is_in_front_hides_it_when_it_gets_there) {
  bool hidden = false;
  PointerFacts now = kMenu;
  now.in_front = false;
  CHECK(follow_pointer(hidden, now) == PointerStep::none);
  CHECK(follow_pointer(hidden, kMenu) == PointerStep::hide);
  CHECK(follow_pointer(hidden, kMenu) == PointerStep::none);  // once
}

TEST(full_screen_or_a_resize_hides_it_anew) {
  bool hidden = false;
  PointerFacts now = kMenu;
  now.shaken = true;
  CHECK(follow_pointer(hidden, now) == PointerStep::hide);
  CHECK(follow_pointer(hidden, now) == PointerStep::hide_anew);
  now.unwanted = false;  // a menu that uses the system's pointer
  CHECK(follow_pointer(hidden, now) == PointerStep::give_back);
  CHECK(follow_pointer(hidden, now) == PointerStep::none);
}

TEST(it_is_given_back_off_the_window_and_to_the_look) {
  for (const int why : {0, 1, 2}) {
    bool hidden = true;
    PointerFacts now = kMenu;
    if (why == 0) now.over = false;
    if (why == 1) now.in_front = false;
    if (why == 2) now.relative = true;
    CHECK(follow_pointer(hidden, now) == PointerStep::give_back);
    CHECK(!hidden);
    CHECK(follow_pointer(hidden, kMenu) == PointerStep::hide);
  }
}

TEST(the_look_gives_it_back_where_it_was_and_never_in_a_corner) {
  const auto back = [](float x, float y, int w, int h) { return pointer_home({x, y}, w, h); };
  CHECK(back(200, 90, 640, 400).x == 200 && back(200, 90, 640, 400).y == 90);
  // At an edge, outside the window (another screen), or never known: the middle.
  for (const PointerPlace was :
       {PointerPlace{0, 0}, {639, 399}, {300, 2}, {-900, 100}, {300, 4000}, {}}) {
    CHECK(back(was.x, was.y, 640, 400).x == 320 && back(was.x, was.y, 640, 400).y == 200);
  }
  CHECK(back(600, 90, 320, 200).x == 160);  // the window is smaller than it was
}

}  // namespace
