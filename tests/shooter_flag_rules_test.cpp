// CAPTURE THE FLAG'S SHARED RULES: what a touch does, the one bonus a kill earns and its order, how
// long a deed is remembered.
//
// ge:summary Tests: capture the flag's shared rules (touch, kill bonuses, memory of deeds)
// ge:keywords test capture-the-flag flag-rules flag_touch flag_kill flag_help
// ge:skill shooter testing
#include "check.hpp"
#include "shooter/flag_rules.hpp"

namespace sh = ge::shooter;

TEST(a_touch_takes_brings_back_or_captures) {
  CHECK(sh::flag_touch(false, false, false) == sh::FlagTouch::take);
  CHECK(sh::flag_touch(false, true, false) == sh::FlagTouch::take);  // theirs, where it lies
  CHECK(sh::flag_touch(true, true, false) == sh::FlagTouch::bring_back);
  CHECK(sh::flag_touch(true, true, true) == sh::FlagTouch::bring_back);  // no capture off base
  CHECK(sh::flag_touch(true, false, true) == sh::FlagTouch::capture);
  CHECK(sh::flag_touch(true, false, false) == sh::FlagTouch::nothing);
}

TEST(a_kill_earns_the_first_bonus_that_fits) {
  const auto yes = [] { return true; };
  const auto no = [] { return false; };
  CHECK(sh::flag_kill(true, true, yes, yes) == sh::FlagKill::carrier_killed);
  CHECK(sh::flag_kill(false, true, yes, yes) == sh::FlagKill::carrier_avenged);
  CHECK(sh::flag_kill(false, false, yes, yes) == sh::FlagKill::base_held);
  CHECK(sh::flag_kill(false, false, no, yes) == sh::FlagKill::carrier_guarded);
  CHECK(sh::flag_kill(false, false, no, no) == sh::FlagKill::none);
}

TEST(a_deed_is_remembered_for_its_time_and_never_before_it_happened) {
  CHECK(!sh::flag_recent(0, 500, sh::kFlagGrudgeMs));  // never done
  CHECK(sh::flag_recent(1000, 8999, sh::kFlagGrudgeMs));
  CHECK(!sh::flag_recent(1000, 9000, sh::kFlagGrudgeMs));
  const sh::FlagHelp h = sh::flag_help(1000, 5000, 12000);
  CHECK(!h.returned);
  CHECK(h.killed_carrier);
}
