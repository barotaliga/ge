// Which way a film's people face and look (engine/movie/moment.hpp).
//
// ge:summary Tests: turns and looks of staged actors and of a recording's players, and a given one
// ge:keywords test movie facing looks turns faced look_pitch recorded jump
// ge:skill movie testing
// ge:test tests/movie_facing_test.cpp
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "core/math.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"

namespace mv = ge::movie;

namespace {

constexpr double kDegree = ge::core::kPi / 180;
bool near(double a, double b, double by = 0.01) {
  return std::fabs(ge::core::angle_diff(a, b)) < by;
}

bool planned(const std::string& text, mv::Plan& plan, std::string& says) {
  mv::Script script;
  std::vector<mv::Problem> problems;
  const bool ok = mv::read_script(text, script, problems) &&
                  mv::make_plan(script, mv::practice_stage(), plan, problems);
  says = mv::problem_text(problems);
  return ok;
}

const std::string kStaged =
    "map hall\nmark a 100 200 0\nmark b 400 200 0\nactor r figure guard at a\n"
    "camera c at 40 40 90 looks at r\nscene \"s\"\n  cut to c\n";
const std::string kRecorded =
    "demo d round.demo\nplayer ada \"Ada\"\nplayer bo \"Bo\"\n"
    "camera c at 420 40 120 looks at ada\nscene \"one\" from d 2 to 6\n  cut to c\n";

}  // namespace

TEST(someone_staged_faces_the_way_they_jump_and_looks_as_told) {
  mv::Plan p;
  std::string says;
  CHECK_MSG(planned(kStaged + "  r turns to 90\n  wait 2\n  r jumps to b high 100\n"
                              "  r looks up 30 left 40\n  wait 2\n  r looks ahead\n  wait 1\n",
                    p, says),
            says);
  // The game's own 90 degrees are the engine's 0; the jump goes along +x.
  CHECK(near(mv::moment_at(p, 1.9).actors[0].yaw, 0));
  CHECK(near(mv::moment_at(p, 2.8).actors[0].yaw, 90 * kDegree));
  const mv::ActorMoment up = mv::moment_at(p, 4.5).actors[0];
  CHECK(near(up.look_yaw, up.yaw - 40 * kDegree) && near(up.look_pitch, 30 * kDegree));
  const mv::ActorMoment level = mv::moment_at(p, p.seconds).actors[0];
  CHECK(near(level.look_yaw, level.yaw) && near(level.look_pitch, 0));
}

TEST(a_film_turns_a_recordings_player_and_gives_them_back) {
  mv::Plan p;
  std::string says;
  CHECK_MSG(planned(kRecorded +
                        "  ada turns to 90\n  ada looks up 20\n  at 1 ada turns ahead\n"
                        "  at 2 ada looks at bo\n  at 2 bo looks down 10\n"
                        "  at 3 ada looks as recorded\n"
                        "scene \"two\" from d 2 to 6\n  cut to eyes of ada\n  ada looks left 90\n",
                    p, says),
            says);
  const auto ada = [&](double t) {
    const mv::Moment m = mv::moment_at(p, t);
    for (const mv::Faced& f : m.faced)
      if (f.player == 0) return f;
    return mv::Faced{-1, 0, 0};
  };
  const auto recorded = [&](double at) { return mv::taken_at(p.footage[0].players[0], at); };
  // At once as the scene begins, and smoothly later.
  CHECK(near(ada(0).yaw, 0) && near(ada(0).pitch, 20 * kDegree));
  CHECK(near(ada(1.95).yaw, recorded(3.95).yaw, 0.1));
  CHECK(mv::moment_at(p, 2.9).faced.size() == 2);
  CHECK(ada(2.9).player == 0 && std::fabs(ada(2.9).pitch) < 0.01);
  double last = ada(0).yaw;
  for (int i = 1; i < 180; i++) {
    const double yaw = ada(i / 60.0).yaw;
    CHECK(near(yaw, last, 0.35));
    last = yaw;
  }
  CHECK(ada(3.99).player == 0 || ada(3.99).player == -1);
  // The next scene begins as it was recorded, but for what it says itself; through their eyes too.
  const mv::Moment eyes = mv::moment_at(p, 5);
  CHECK(near(eyes.pose.yaw, recorded(3).yaw - 90 * kDegree));
  CHECK(mv::moment_at(p, 5).faced.size() == 1);
}

TEST(what_a_film_cannot_turn_is_said) {
  mv::Plan p;
  std::string says;
  CHECK(!planned(kRecorded + "  ada walks to bo\n", p, says));
  CHECK(says.find("turns ahead") != says.npos);
  CHECK(!planned(kStaged + "  r looks up 120\n", p, says));
  CHECK(!planned(kStaged + "  r looks as recorded\n", p, says));
  CHECK(planned(kStaged + "  r looks left 90\n  wait 1\n", p, says));
  CHECK(says.find("turns to") != says.npos);
}
