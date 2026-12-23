// Points held by pressing: enough presses take a flag, the other side's undo what was begun, and
// left alone it slips back.
//
// ge:summary Test: a flag taken by presses, undone by the other side, slipping back
// ge:keywords test held-point capture-point flag press slip freed-first
// ge:skill shooter testing
#include "shooter/held_points.hpp"

#include "check.hpp"

namespace sh = ge::shooter;
using sh::HeldChange;

TEST(enough_presses_take_a_flag_and_its_own_side_presses_for_nothing) {
  sh::HeldPoint p;
  const sh::HeldPointRule rule{.presses = 3};
  CHECK(sh::held_press(p, rule, 1, 0) == HeldChange::pressed);
  CHECK(sh::held_press(p, rule, 1, 100) == HeldChange::pressed);
  CHECK(sh::held_share(p, rule) > 0.6f && sh::held_share(p, rule) < 0.7f);
  CHECK(p.side == 0);
  CHECK(sh::held_press(p, rule, 1, 200) == HeldChange::taken);
  CHECK(p.side == 1 && sh::held_share(p, rule) == 0.0f);
  CHECK(sh::held_press(p, rule, 1, 300) == HeldChange::none);
  CHECK(sh::held_press(p, rule, 0, 300) == HeldChange::none);
}

TEST(the_holder_undoes_what_the_other_side_began) {
  sh::HeldPoint p{.side = 1};
  const sh::HeldPointRule rule{.presses = 3};
  sh::held_press(p, rule, 2, 0);
  sh::held_press(p, rule, 2, 100);
  CHECK(sh::held_press(p, rule, 1, 200) == HeldChange::undone && p.presses == 1);
  CHECK(sh::held_press(p, rule, 1, 300) == HeldChange::undone && p.by == 0);
  CHECK(sh::held_press(p, rule, 1, 400) == HeldChange::none);
  CHECK(p.side == 1);
}

TEST(left_alone_it_slips_back_and_presses_too_soon_do_not_count) {
  sh::HeldPoint p{.side = 1};
  const sh::HeldPointRule rule{.presses = 3, .gap_ms = 200, .slip_ms = 1000};
  CHECK(sh::held_press(p, rule, 2, 0) == HeldChange::pressed);
  CHECK(sh::held_press(p, rule, 2, 199) == HeldChange::none);
  CHECK(sh::held_press(p, rule, 2, 200) == HeldChange::pressed);
  CHECK(sh::held_frame(p, rule, 1199) == HeldChange::none);
  CHECK(sh::held_frame(p, rule, 1200) == HeldChange::slipped);
  CHECK(p.side == 1 && p.presses == 0);
  CHECK(sh::held_frame(p, rule, 9000) == HeldChange::none);
}

TEST(a_flag_freed_first_takes_two_rounds) {
  sh::HeldPoint p{.side = 1};
  const sh::HeldPointRule rule{.presses = 2, .freed_first = true};
  sh::held_press(p, rule, 2, 0);
  CHECK(sh::held_press(p, rule, 2, 10) == HeldChange::freed && p.side == 0);
  sh::held_press(p, rule, 2, 20);
  CHECK(sh::held_press(p, rule, 2, 30) == HeldChange::taken && p.side == 2);
}
