// A film's moments (engine/movie/moment.hpp).
//
// ge:summary Tests: a film's moments: any order, no slide, the dolly zoom's size, lens and blur
// ge:keywords test movie moment_at dolly-zoom lens focal-length blur follow eyes
// ge:skill movie testing
// ge:test tests/movie_moment_test.cpp
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"

namespace mv = ge::movie;

namespace {

bool planned(std::string_view text, mv::Plan& plan, std::string* says = nullptr) {
  mv::Script script;
  std::vector<mv::Problem> problems;
  const bool ok = mv::read_script(text, script, problems) &&
                  mv::make_plan(script, mv::practice_stage(), plan, problems);
  if (says) *says = mv::problem_text(problems);
  return ok;
}

double size_of(const mv::Moment& m, const mv::Vec3& at) {
  const double dx = at.x - m.pose.eye.x, dy = at.y - m.pose.eye.y, dz = at.z - m.pose.eye.z;
  return 1 / (std::sqrt(dx * dx + dy * dy + dz * dz) * std::tan(m.pose.fov_y / 2));
}

}  // namespace

TEST(a_moment_is_the_same_from_anywhere) {
  mv::Plan p;
  CHECK(planned(mv::practice_film(), p));
  const mv::Moment first = mv::moment_at(p, 9.3);
  for (const double t : {17.0, 0.2, 12.0, 3.0}) mv::moment_at(p, t);
  const mv::Moment again = mv::moment_at(p, 9.3);
  CHECK_BITS(first.pose.eye.x, again.pose.eye.x);
  CHECK_BITS(first.pose.yaw, again.pose.yaw);
  CHECK_BITS(first.actors[0].pos.z, again.actors[0].pos.z);
  CHECK_BITS(first.actors[0].legs.at_s, again.actors[0].legs.at_s);
}

TEST(a_dolly_zoom_keeps_its_subject_as_large) {
  mv::Plan p;
  CHECK(
      planned("map hall\nmark a 100 200 0\nactor r figure guard at 300 200 0\n"
              "camera c at 40 200 52 looks at r lens 85\nscene \"s\"\n  cut to c\n"
              "  c dolly zooms to 0.4 over 2\n  wait 2\n",
              p));
  const mv::Moment from = mv::moment_at(p, 0), mid = mv::moment_at(p, 1), to = mv::moment_at(p, 2);
  const mv::Vec3 head{300, 52, 200};
  CHECK(std::fabs(size_of(mid, head) / size_of(from, head) - 1) < 0.01);
  CHECK(std::fabs(size_of(to, head) / size_of(from, head) - 1) < 0.01);
  CHECK(to.pose.fov_y > from.pose.fov_y * 2);
  CHECK(std::fabs(from.lens.mm - 85) < 0.1 && to.lens.mm < 40);
}

TEST(a_long_open_lens_blurs_more) {
  const double m = 1.0 / 32;
  CHECK(mv::lens_blur({35, 0, 100}, m, 24) == 0);
  CHECK(mv::lens_blur({85, 1.8, 100}, m, 24) > mv::lens_blur({85, 8, 100}, m, 24));
  CHECK(mv::lens_blur({85, 2.8, 100}, m, 24) > mv::lens_blur({24, 2.8, 100}, m, 24));
}

TEST(no_leap_between_cuts) {
  mv::Plan p;
  CHECK(planned(mv::practice_film(), p));
  mv::Moment last = mv::moment_at(p, 0);
  for (double t = 1.0 / 60; t < p.seconds; t += 1.0 / 60) {
    mv::Moment m = mv::moment_at(p, t);
    const auto far = [](const mv::Vec3& a, const mv::Vec3& b) {
      return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z);
    };
    if (m.shot == last.shot) CHECK(far(m.pose.eye, last.pose.eye) < 20);
    CHECK(far(m.actors[0].pos, last.actors[0].pos) < 14);
    last = std::move(m);
  }
}

TEST(through_a_players_eyes) {
  mv::Plan p;
  CHECK(planned(mv::practice_cuts(), p));
  const mv::Moment m = mv::moment_at(p, 2.5);
  CHECK(m.camera == -1 && m.eyes == 0);
  CHECK(m.source.footage && std::fabs(m.source.at_s - 4.5) < 1e-9);
  const mv::Taken ada = mv::taken_at(m.source.footage->players[0], 4.5);
  CHECK(std::fabs(m.pose.eye.x - ada.pos.x) < 1e-6);
  CHECK(std::fabs(m.pose.eye.y - ada.pos.y - 22) < 1e-6);
}
