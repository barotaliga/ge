// Stills and sheets of a film (engine/movie/shots.hpp), and the commands that take them.
//
// ge:summary Tests: a film's times to look at, a sheet's size and labels, scenes found by name
// ge:keywords test movie shots stills contact-sheet times_of scene_named
// ge:skill movie testing
// ge:test tests/movie_shots_test.cpp
#include <algorithm>

#include "check.hpp"
#include "movie/practice.hpp"
#include "movie/shots.hpp"

namespace mv = ge::movie;

TEST(times_and_a_sheet) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  mv::Plan plan;
  CHECK(mv::read_script(mv::practice_film(), s, problems));
  CHECK(mv::make_plan(s, mv::practice_stage(), plan, problems));
  const mv::Span all = mv::span_of(plan, -1);
  CHECK(all.from_s == 0 && all.to_s == plan.seconds);
  const std::vector<double> even = mv::times_of(plan, all, {mv::Look::At::evenly, 5});
  CHECK(even.size() == 5 && std::abs(even[2] - plan.seconds / 2) < 1e-9);
  const std::vector<double> cuts = mv::times_of(plan, all, {mv::Look::At::cuts, 0});
  CHECK(cuts.size() >= plan.shots.size() && std::ranges::is_sorted(cuts));
  CHECK(mv::scene_named(plan, "1") == 0 && mv::scene_named(plan, plan.scenes[0].name) == 0);
  CHECK(mv::scene_named(plan, "99") == -1 && mv::scene_named(plan, "nowhere") == -1);

  mv::FilmHooks hooks;
  int drawn = 0;
  hooks.draw = [&](const mv::Moment&, ge::lab::Picture& p, std::string&) {
    drawn++;
    std::ranges::fill(p.rgba, uint8_t(200));
    return true;
  };
  mv::Sheet sheet(plan, nullptr, even, 3, 160);
  std::string error;
  while (!sheet.finished()) CHECK(sheet.next(hooks, error));
  CHECK(drawn == 5 && sheet.picture().width == 3 * 170 + 10);
}
