// engine/server/error_storm.hpp: errors spread out never make a storm; the fourth within 100 ms of
// the one before does, and the count starts again after it; a gap past 100 ms starts a new row.
//
// ge:summary Tests for errors in a row: the fourth close behind the last is fatal
// ge:keywords test error-storm drop-error fatal errors-in-a-row
// ge:skill testing net
#include <cstdint>

#include "check.hpp"
#include "server/error_storm.hpp"

namespace gs = ge::server;

TEST(errors_spread_out_never_make_a_storm) {
  gs::ErrorStorm s;
  for (int i = 0; i < 20; ++i) CHECK(!gs::error_storm(s, int64_t{i} * 150'000));
}

TEST(the_fourth_close_behind_the_last_is_fatal_and_the_count_starts_again) {
  gs::ErrorStorm s;
  CHECK(!gs::error_storm(s, 1'000'000));
  CHECK(!gs::error_storm(s, 1'050'000));
  CHECK(!gs::error_storm(s, 1'150'000));  // exactly 100 ms after: still in the row
  CHECK(gs::error_storm(s, 1'200'000));
  CHECK(!gs::error_storm(s, 1'210'000));  // a new row
}

TEST(a_long_gap_starts_a_new_row) {
  gs::ErrorStorm s;
  CHECK(!gs::error_storm(s, 0));
  CHECK(!gs::error_storm(s, 10'000));
  CHECK(!gs::error_storm(s, 20'000));
  CHECK(!gs::error_storm(s, 500'000));  // too late: one in a new row
  CHECK(!gs::error_storm(s, 510'000));
  CHECK(!gs::error_storm(s, 520'000));
  CHECK(gs::error_storm(s, 530'000));
}
