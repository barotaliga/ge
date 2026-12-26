// engine/platform/pointer_hide.hpp: the pointer hidden only while it is the window's, and anew when
// the system may have brought it back.
//
// ge:summary Test: when the system's pointer is hidden, given back and hidden anew
// ge:keywords test pointer cursor hide focus full-screen alt-tab menu
// ge:skill testing platform
#include "platform/pointer_hide.hpp"

#include "check.hpp"

namespace {

using ge::platform::follow_pointer;
using ge::platform::PointerFacts;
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

}  // namespace
