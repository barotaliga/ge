// How a film's people die (engine/movie/deaths.hpp).
//
// ge:summary Tests: dies limp, gibbed or in an animation, its push, its flight, what cannot be
// ge:keywords test movie dies death limp gibbed force push flight
// ge:skill movie testing
// ge:test tests/movie_deaths_test.cpp
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"

namespace mv = ge::movie;

namespace {

bool planned(const std::string& lines, mv::Plan& plan, std::string& says,
             const mv::Stage& stage = mv::practice_stage()) {
  mv::Script script;
  std::vector<mv::Problem> problems;
  const bool ok = mv::read_script(
                      "map hall\nmark a 300 200 0\nmark b 400 200 0\nactor r figure guard at a\n"
                      "actor k figure guard at b\ncamera c at 40 40 90 looks at r\n"
                      "scene \"s\"\n  cut to c\n" +
                          lines,
                      script, problems) &&
                  mv::make_plan(script, stage, plan, problems);
  says = mv::problem_text(problems);
  return ok;
}
mv::Death death_of(const mv::ActorMoment& a) { return a.dead ? *a.dead : mv::Death{}; }
bool near(double a, double b, double by = 0.01) { return std::fabs(a - b) < by; }

}  // namespace

TEST(thrown_limp_away_from_who_did_it) {
  mv::Plan p;
  std::string says;
  CHECK_MSG(planned("  wait 1\n  r fires at k\n  k dies ragdoll from r force 500 up 30\n", p, says),
            says);
  CHECK(says.empty());
  CHECK(!mv::moment_at(p, 0.9).actors[1].dead);
  const mv::ActorMoment k = mv::moment_at(p, 1.25).actors[1];
  CHECK(k.dead && death_of(k).how == mv::Death::How::limp && near(k.dead_s, 0.25));
  // Along +x, away from him, half of it up.
  CHECK(near(death_of(k).push.x, 433.01) && near(death_of(k).push.y, 250) &&
        near(death_of(k).push.z, 0));
  CHECK(near(k.pos.x, 400 + 433.01 * 0.25, 1) && near(k.pos.y, 250 * 0.25 - 400 * 0.0625, 1));
  CHECK(near(mv::moment_at(p, p.seconds).actors[1].pos.y, 0) || p.seconds > 1);
  // The same whichever way it is come to.
  CHECK_BITS(mv::moment_at(p, 1.25).actors[1].pos.x, k.pos.x);
}

TEST(in_an_animation_and_back_again) {
  mv::Plan p;
  std::string says;
  CHECK(
      planned("  k dies playing fall\n  wait 1\n  k walks to a\n  k appears at b\n"
              "  k walks to a\n",
              p, says));
  CHECK(says.find("k is dead by then") != says.npos);
  const mv::ActorMoment k = mv::moment_at(p, 1.5).actors[1];
  CHECK(k.dead && death_of(k).how == mv::Death::How::clip);
  CHECK(p.actors[1].figure->clips[size_t(k.legs.clip)].name == "fall");
  CHECK(near(k.pos.x, 400));
  const mv::ActorMoment after = mv::moment_at(p, p.seconds).actors[1];
  CHECK(!after.dead && near(after.pos.x, 300, 1));
  CHECK(p.actors[1].figure->clips[size_t(after.legs.clip)].name != "fall");
}

TEST(gibbed_in_a_jump_keeps_its_speed) {
  mv::Plan p;
  std::string says;
  CHECK(planned("  k jumps to a high 100 meanwhile\n  wait 0.3\n  k dies gibbed toward 90\n", p,
                says));
  const mv::ActorMoment k = mv::moment_at(p, 0.5).actors[1];
  CHECK(k.dead && death_of(k).how == mv::Death::How::gibbed);
  CHECK(near(death_of(k).vel.x - death_of(k).push.x, -100, 2));
  CHECK(death_of(k).push.z > 250 && death_of(k).pos.y > 50);
}

TEST(what_a_game_cannot_do_is_said_and_done_otherwise) {
  mv::Stage stage = mv::practice_stage();
  stage.figures[0].limp = stage.figures[0].gibs = false;
  mv::Plan p;
  std::string says;
  CHECK(planned("  k dies gibbed\n", p, says, stage));
  CHECK(says.find("to pieces") != says.npos);
  CHECK(p.actors[1].deaths[0].how == mv::Death::How::clip);
  CHECK(planned("  k dies playing swoon\n", p, says));
  CHECK(says.find("it dies in fall") != says.npos);
  CHECK(!planned("  k dies up 120\n", p, says));
  CHECK(!planned("  k dies slowly\n", p, says));
}
