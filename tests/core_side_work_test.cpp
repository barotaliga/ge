// engine/core/side_work.hpp: every piece once whatever the threads, the share that never goes back,
// a stop seen by all, calls inside a piece, and a piece that throws.
//
// ge:summary Test: side work's pieces, its share, giving up, calls inside a piece, a throw
// ge:keywords test side work pieces share give-up nested throw threads
// ge:skill testing perf
#include "core/side_work.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"

namespace {

using ge::core::Ended;
using ge::core::Leg;
using ge::core::run_pieces;
using ge::core::SideJob;
using ge::core::SideThreads;

const std::vector<SideThreads> kWays = {{false, 1}, {false, 4}, {true, 1}, {true, 4}, {true, 0}};

TEST(every_piece_runs_once_whatever_the_threads) {
  for (const SideThreads& how : kWays) {
    for (const size_t pieces : {0, 1, 7, 500}) {
      std::vector<std::atomic<int>> times(pieces);
      CHECK(run_pieces(pieces, how, {}, [&](size_t i) { times[i]++; }) == Ended::done);
      CHECK(std::all_of(times.begin(), times.end(), [](const auto& n) { return n == 1; }));
    }
  }
}

TEST(beside_a_game_the_caller_does_none_of_it) {
  const std::thread::id caller = std::this_thread::get_id();
  std::atomic<int> here{0};
  const auto count = [&](size_t) { here += std::this_thread::get_id() == caller; };
  run_pieces(50, {true, 2}, {}, count);
  CHECK(here == 0);
  run_pieces(50, {false, 1}, {}, count);
  CHECK(here == 50);
}

TEST(one_to_sixteen_threads) {
  const size_t rule = ge::core::side_threads({});
  CHECK(rule >= 1 && rule <= 16);
  CHECK(ge::core::side_threads({true, 99}) == 16);
}

TEST(a_thread_that_gives_way_still_works) {
  int done = 0;
  std::thread([&] {
    ge::core::give_way();
    done = 1;
  }).join();
  CHECK(done == 1);
}

TEST(a_legs_parts_add_up_and_the_share_never_goes_back) {
  SideJob job;
  const Leg second = job.leg().part(0.5, 1);
  CHECK(job.leg().part(0, 0.5).go_on(0.5));
  CHECK_BITS(job.share(), 0.25);
  CHECK(second.part(0, 0.5).go_on(1));
  CHECK_BITS(job.share(), 0.75);
  second.go_on(0.1);  // ignored: behind what was said
  CHECK_BITS(job.share(), 0.75);
  second.go_on(7);
  CHECK_BITS(job.share(), 1);
  CHECK(Leg{}.part(0, 1).go_on(0.3));  // nobody watches
}

TEST(the_share_rises_while_the_crew_works) {
  SideJob job;
  std::atomic<bool> seen{false};
  std::thread watcher([&] {
    while (job.share() < 1) {
      if (job.share() > 0) seen = true;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  });
  run_pieces(20, {true, 2}, job.leg(),
             [](size_t) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); });
  watcher.join();
  CHECK(seen);
}

TEST(a_job_given_up_starts_no_more_and_gives_no_result) {
  for (const SideThreads& how : kWays) {
    SideJob job;
    std::atomic<int> ran{0};
    const Ended end = run_pieces(1000, how, job.leg(), [&](size_t i) {
      ran++;
      if (i == 5) job.give_up();
    });
    CHECK(end == Ended::given_up);
    // With one at work none begins after it; among several the rest may all be done before it says
    // so.
    if (how.most == 1) CHECK(ran == 6);
    CHECK(job.share() < 1);
    CHECK(!job.leg().go_on(0.5));
  }
  SideJob late;  // on the very last piece
  CHECK(run_pieces(3, {false, 1}, late.leg(), [&](size_t i) {
          if (i == 2) late.give_up();
        }) == Ended::given_up);
}

TEST(a_call_inside_a_piece_stays_on_its_thread) {
  std::atomic<int> elsewhere{0}, ran{0};
  run_pieces(6, {true, 3}, {}, [&](size_t) {
    const std::thread::id outer = std::this_thread::get_id();
    run_pieces(9, {true, 3}, {}, [&](size_t) {
      ran++;
      elsewhere += std::this_thread::get_id() != outer;
    });
  });
  CHECK(ran == 54);
  CHECK(elsewhere == 0);
}

TEST(a_piece_that_throws_reaches_the_caller_after_all_have_ended) {
  for (const SideThreads& how : kWays) {
    std::atomic<int> ran{0};
    std::string said;
    try {
      run_pieces(1000, how, {}, [&](size_t i) {
        ran++;
        if (i == 3) throw std::runtime_error("piece 3");
      });
    } catch (const std::runtime_error& e) {
      said = e.what();
    }
    CHECK(said == "piece 3");
    // With one at work none begins after it; among several the rest may all be done before it is
    // caught.
    if (how.most == 1) CHECK(ran == 4);
  }
}

}  // namespace
