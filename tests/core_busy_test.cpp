// The background jobs' list (engine/core/busy.hpp): on it while they run, in the order they began.
//
// ge:summary Test: background jobs listed while they run, their words and shares, resting, threads
// ge:keywords busy background job list test
// ge:skill perf testing
#include "core/busy.hpp"

#include <thread>
#include <vector>

#include "check.hpp"

using ge::core::Busy;
using ge::core::busy_rows;

TEST(a_job_is_listed_while_it_runs) {
  CHECK(!ge::core::anyone_busy());
  {
    Busy first("Upscaling textures");
    Busy second("Reading demos", 0.25);
    CHECK(ge::core::anyone_busy());
    auto rows = busy_rows();
    CHECK(rows.size() == 2);
    CHECK(rows[0].words == "Upscaling textures");
    CHECK(rows[0].share < 0);
    CHECK(rows[1].share == 0.25);
    first.say("Upscaling HUD");
    first.share(7);
    second.rest(true);
    rows = busy_rows();
    CHECK(rows.size() == 1);
    CHECK(rows[0].words == "Upscaling HUD");
    CHECK(rows[0].share == 1);
    second.rest(false);
    CHECK(busy_rows().size() == 2);
    CHECK(busy_rows(3600).empty());  // begun just now
  }
  CHECK(!ge::core::anyone_busy());
  CHECK(busy_rows().empty());
}

TEST(jobs_on_many_threads) {
  std::vector<std::thread> crew;
  crew.reserve(4);
  for (int t = 0; t < 4; t++)
    crew.emplace_back([] {
      for (int i = 0; i < 200; i++) {
        Busy b("Reading demos");
        b.share(i / 200.0);
        (void)busy_rows();
      }
    });
  for (std::thread& t : crew) t.join();
  CHECK(!ge::core::anyone_busy());
}
