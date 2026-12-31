// A recording's players and a scene's clock over it (engine/movie/footage.hpp).
//
// ge:summary Tests: players of a recording between frames, leaps kept, the slowed clock both ways
// ge:keywords test movie footage taken_at stretch pace slow-motion
// ge:skill movie testing
// ge:test tests/movie_footage_test.cpp
#include <cmath>

#include "check.hpp"
#include "movie/footage.hpp"

namespace mv = ge::movie;

TEST(between_two_frames_but_not_across_a_leap) {
  mv::FootagePlayer p{"Ada", 22, {}};
  p.frames.resize(3);
  p.frames[0].pos = {0, 0, 0};
  p.frames[1].at_s = 0.1, p.frames[1].pos = {30, 0, 0};
  p.frames[2].at_s = 0.2, p.frames[2].pos = {2000, 0, 500};
  CHECK(std::fabs(mv::taken_at(p, 0.05).pos.x - 15) < 1e-9);
  const double x = mv::taken_at(p, 0.15).pos.x;
  CHECK(x == 30 || x == 2000);
  CHECK(mv::taken_at(p, -1).pos.x == 0 && mv::taken_at(p, 9).pos.x == 2000);
}

TEST(found_by_name_or_number) {
  mv::Footage f;
  f.players = {{"Ada", 22, {}}, {"Bo", 22, {}}};
  CHECK(f.player("bo") == 1 && f.player("#1") == 0);
  CHECK(f.player("Cy") == -1 && f.player("#3") == -1);
}

TEST(a_slowed_clock_runs_both_ways) {
  mv::Stretch s;
  s.from_s = 10, s.to_s = 20, s.start = 60;
  s.paces = {{10, 10, 1, 1}, {12, 13, 1, 0.25}, {17, 17.5, 0.25, 1}};
  double last = s.at(10);
  CHECK(last == 60);
  for (int i = 1; i < 100; i++) {
    const double t = 10 + i * 0.1;
    const double at = s.at(t);
    CHECK(at > last && std::fabs(s.film(at) - t) < 1e-6);
    last = at;
  }
  CHECK(std::fabs(s.speed(15) - 0.25) < 1e-9 && std::fabs(s.speed(19) - 1) < 1e-9);
}
