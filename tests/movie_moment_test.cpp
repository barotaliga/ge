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
  for (int i = 1; i < p.seconds * 60; i++) {
    mv::Moment m = mv::moment_at(p, i / 60.0);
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

namespace {
constexpr std::string_view kStart =
    "map hall\nmark a 100 200 0\nmark b 400 200 0\nmark up 400 200 60\n"
    "actor r figure guard at a\ncamera c at 40 40 90 looks at r\nscene \"s\"\n  cut to c\n";
}  // namespace

TEST(evenly_is_one_pace_from_end_to_end) {
  mv::Plan p;
  CHECK(planned(
      std::string(kStart) + "  r moves to b over 2 evenly\n  r moves to a over 2 evenly\n", p));
  CHECK(std::fabs(p.seconds - 4) < 1e-9);
  for (int i = 0; i < 20; i++) {
    const double t = i * 0.1;
    const mv::Moment m = mv::moment_at(p, t);
    CHECK(std::fabs(m.actors[0].pos.x - (100 + 150 * t)) < 1e-6);
    CHECK(std::fabs(m.actors[0].vel.x - 150) < 1e-6);
  }
}

TEST(a_jump_falls_as_things_fall) {
  mv::Plan p;
  CHECK(planned(std::string(kStart) + "  r jumps to b high 100\n", p));
  // Up 100 units and down again under 800 units a second a second: half a second each.
  CHECK(std::fabs(p.seconds - 1) < 1e-6);
  for (int i = 0; i < 20; i++) {
    const double t = i * 0.05;
    const mv::ActorMoment r = mv::moment_at(p, t).actors[0];
    CHECK(std::fabs(r.pos.x - (100 + 300 * t)) < 1e-6);
    CHECK(std::fabs(r.pos.y - (400 * t - 400 * t * t)) < 1e-6);
    CHECK(r.moving);
  }
  // Onto something 60 up, 40 over it: 100 up and 40 down; and slower, for as long as it is said.
  CHECK(planned(std::string(kStart) + "  r jumps to up high 40\n", p));
  CHECK(std::fabs(p.seconds - (0.5 + std::sqrt(0.1))) < 1e-6);
  CHECK(planned(std::string(kStart) + "  r jumps to up high 40 over 3\n", p));
  CHECK(std::fabs(p.seconds - 3) < 1e-9);
  double top = 0;
  for (int i = 0; i <= 300; i++) top = std::max(top, mv::actor_place(p, 0, i / 100.0).y);
  CHECK(std::fabs(top - 100) < 0.05);
}

TEST(the_last_picture_of_a_move_goes_on_as_it_went) {
  mv::Plan p;
  CHECK(planned(std::string(kStart) + "  r moves to b over 1 evenly\n  r appears at a\n  wait 1\n",
                p));
  for (const double t : {0.5, 0.995, 0.9999999}) {
    const mv::ActorMoment r = mv::moment_at(p, t).actors[0];
    CHECK(r.moving && std::fabs(r.vel.x - 300) < 1);
  }
  CHECK(!mv::moment_at(p, 1).actors[0].moving);
}

TEST(a_staged_scene_in_slow_motion) {
  mv::Plan p;
  std::string says;
  // A second of flight, its second half at a quarter of the pace: 0.5 + 0.5 / 0.25.
  CHECK(planned(
      std::string(kStart) +
          "  together\n    r moves to b over 1 evenly\n    in order\n      wait 0.5\n"
          "      speed to 0.25\n      effect explosion at a\n      wait 0.4\n    end\n  end\n"
          "  speed to 1\n  r moves to a over 1 evenly\n",
      p, &says));
  CHECK(says.empty());
  CHECK(std::fabs(p.seconds - 3.5) < 1e-6);
  const mv::Moment m = mv::moment_at(p, 1.5);
  CHECK(std::fabs(m.actors[0].pos.x - (100 + 300 * 0.75)) < 1e-6);
  CHECK(std::fabs(m.actors[0].vel.x - 300) < 1e-3);  // of its own time
  CHECK(std::fabs(m.pace - 0.25) < 1e-9 && std::fabs(m.world_s - 0.75) < 1e-9);
  CHECK(m.under.size() == 1 && std::fabs(m.under[0].age_s - 0.25) < 1e-6);
  CHECK(std::fabs(mv::moment_at(p, 3).actors[0].pos.x - 250) < 1e-5);
  // The next scene is as fast as the film.
  CHECK(planned(std::string(kStart) +
                    "  speed to 0.5\n  r moves to b over 1\nscene \"t\"\n  r moves to a over 1\n",
                p));
  CHECK(std::fabs(p.seconds - 3) < 1e-6);
}
