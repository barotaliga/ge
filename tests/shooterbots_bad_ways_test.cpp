// WAYS THAT DO NOT WORK (kits/shooterbots/bad_ways.hpp): a place noted once is only noted, the
// second time barred, opened again when its time is up or when it was the only way; a leap that
// ends below with further to go is told as missed, one that gets there is not.
//
// ge:summary Tests: a place noted twice is barred and later forgotten; a missed leap is told
// ge:keywords test bad-way barred-place noted-area missed-leap going-in-rounds
// ge:skill shooterbots testing
#include <vector>

#include "check.hpp"
#include "shooterbots/bad_ways.hpp"

namespace sb = ge::shooterbots;

TEST(a_place_noted_twice_is_barred_until_its_time_is_up) {
  sb::BadWays ways;
  CHECK(!ways.note(7, 10));
  CHECK(!ways.barred(7));
  CHECK(!ways.note(8, 20));
  CHECK(ways.note(7, 50));
  CHECK(ways.barred(7));
  CHECK(!ways.note(7, 60));  // it is already; its time runs from when it was barred
  CHECK(ways.due(111).empty());
  CHECK(ways.note(8, 112) == false);  // forgotten at 110, so noted for the first time
  CHECK(ways.due(141) == std::vector<int32_t>{7});
  CHECK(!ways.barred(7));
}

TEST(the_only_way_is_spared_and_a_new_match_opens_all) {
  sb::BadWays ways({.times = 2, .keep = 90});
  ways.note(7, 0);
  CHECK(ways.note(7, 1));
  ways.spare(7);
  CHECK(!ways.barred(7));
  CHECK(ways.note(7, 2));  // once more and it is asked again
  CHECK(ways.forget() == std::vector<int32_t>{7});
  CHECK(!ways.note(7, 3));
}

TEST(a_leap_that_ends_below_is_told_once) {
  sb::LeapWatch watch;
  CHECK(watch.see({true, 1, 2, 5, 9}) == 0);
  CHECK(watch.see({true, 1, 2, 4.8f, 9}) == 0);  // running up
  CHECK(watch.see({false, 0, 0, -1, 9}) == 0);   // in the air
  CHECK(watch.see({true, 3, 0, 9, 9}) == 2);     // down, and round again
  CHECK(watch.see({true, 3, 0, 9, 9}) == 0);
}

TEST(a_leap_that_gets_there_or_another_goal_is_none_missed) {
  sb::LeapWatch watch;
  watch.see({true, 1, 2, 5, 9});
  CHECK(watch.see({true, 2, 0, 4, 9}) == 0);
  CHECK(watch.see({true, 3, 0, 9, 9}) == 0);  // what comes after is not the leap's
  watch.see({true, 1, 2, 5, 9});
  CHECK(watch.see({true, 3, 0, 9, 8}) == 0);
  watch.see({true, 1, 2, 5, 9});
  CHECK(watch.see({true, 4, 0, 4.5f, 9}) == 0);  // past the ledge, and nearer
}
