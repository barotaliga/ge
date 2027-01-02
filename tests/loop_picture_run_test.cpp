// Runs of pictures (engine/loop/picture_run.hpp): a loop, a stop on the last, one run going on to
// another and round again, a picture held for ever, a clock far past the start, and a walk tick by
// tick held to the pure function.
//
// ge:summary Tests for runs of pictures: loops, stops, chains, long clocks, a walk tick by tick
// ge:keywords test picture run picture_at animation sequence ticks loop
// ge:skill render testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "loop/picture_run.hpp"

using namespace ge::loop;

namespace {

std::vector<PictureRun> runs() {
  return {{{{10, 4}, {11, 4}, {12, 2}}, 0},  // 0 loops
          {{{20, 3}, {21, 5}}, kRunStops},   // 1 stops on its last
          {{{30, 6}}, 3},                    // 2 goes on to 3,
          {{{40, 1}, {41, 2}}, 4},           // 3 to 4,
          {{{50, 4}}, 3},                    // 4 back to 3
          {{{60, 2}, {61, 0}, {62, 9}}, 0},  // 5 holds its second for ever
          {{}, 0}};
}

}  // namespace

TEST(a_run_loops_stops_and_goes_on) {
  const std::vector<PictureRun> r = runs();
  CHECK(picture_at(r, 0, 0).picture == 10 && picture_at(r, 0, 3).picture == 10);
  CHECK(picture_at(r, 0, 4).picture == 11 && picture_at(r, 0, 9).picture == 12);
  CHECK(picture_at(r, 0, 10).picture == 10 && picture_at(r, 0, 10).left == 4);
  CHECK(picture_at(r, 1, 7).picture == 21 && picture_at(r, 1, 1000).picture == 21);
  CHECK(picture_at(r, 1, 1000).left == 0 && picture_at(r, 1, 1000).held == 997);
  CHECK(picture_at(r, 2, 5).picture == 30 && picture_at(r, 2, 6).picture == 40);
  CHECK(picture_at(r, 2, 9).picture == 50 && picture_at(r, 2, 13).picture == 40);
  CHECK(picture_at(r, 5, 1u << 30).picture == 61 && picture_at(r, 5, 9).left == 0);
}

TEST(a_long_clock_answers_as_a_short_one) {
  const std::vector<PictureRun> r = runs();
  const uint64_t far = uint64_t{1} << 60;
  CHECK(picture_at(r, 0, far).picture == picture_at(r, 0, far % 10).picture);
  // Runs 3 and 4 go round every 7 ticks, begun 6 ticks in.
  CHECK(picture_at(r, 2, 6 + 7 * (far / 7) + 2).picture == 41);
}

TEST(a_walk_tick_by_tick_meets_the_function) {
  const std::vector<PictureRun> r = runs();
  for (uint32_t run = 0; run < 6; ++run) {
    uint32_t on = run, step = 0, held = 0;
    for (uint64_t t = 0; t < 200; ++t) {
      const PictureAt at = picture_at(r, run, t);
      CHECK(at.run == on && at.step == step && at.held == held);
      CHECK(at.picture == r[on].steps[step].picture);
      const PictureStep& s = r[on].steps[step];
      ++held;
      if (s.ticks == 0 || held < s.ticks) continue;
      if (step + 1 < r[on].steps.size()) {
        ++step;
        held = 0;
      } else if (r[on].next >= 0) {
        on = static_cast<uint32_t>(r[on].next);
        step = held = 0;
      }
    }
  }
}

TEST(nothing_to_show_is_picture_0) {
  const std::vector<PictureRun> r = runs();
  CHECK(picture_at(r, 6, 5).picture == 0 && picture_at(r, 99, 5).picture == 0);
  CHECK(picture_at({}, 0, 5).picture == 0);
}
