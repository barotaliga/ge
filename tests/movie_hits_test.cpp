// A death `from` someone is held against what that one shot (engine/movie/hits.hpp).
//
// ge:summary Tests: a death by a shot that missed, or by none, is named; hits and blasts are not
// ge:keywords test movie hit miss shot dies from blast slow-motion
// ge:skill movie testing
// ge:test tests/movie_hits_test.cpp
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/hits.hpp"
#include "movie/practice.hpp"
#include "movie/trace.hpp"

namespace mv = ge::movie;

namespace {

// What is said of k, 300 units from r; "-" when the film does not plan.
std::string said(const std::string& lines, std::string* traced = nullptr) {
  mv::Script script;
  std::vector<mv::Problem> problems;
  mv::Plan plan;
  const std::string film =
      "map hall\nmark over 400 200 130\nmark far 400 420 30\nactor r figure guard at 100 200 0 "
      "facing 0\nactor k figure guard at 400 200 0\ncamera c at 40 40 90 looks at r\n"
      "scene \"s\"\n  cut to c\n  wait 1\n" +
      lines + "  wait 1\n";
  mv::Stage stage = mv::practice_stage();
  stage.things.emplace_back("rocketlauncher");
  if (!mv::read_script(film, script, problems) ||
      !mv::make_plan(script, std::move(stage), plan, problems))
    return "-" + mv::problem_text(problems);
  if (traced) {
    mv::Trace t(plan, 0, plan.seconds);
    while (!t.finished()) t.next();
    *traced = t.summary();
  }
  return mv::problem_text(problems);
}
bool has(const std::string& text, const char* part) {
  if (text.find(part) != std::string::npos) return true;
  printf("%s\n", text.c_str());
  return false;
}

}  // namespace

TEST(a_shot_that_went_past_is_named) {
  std::string traced;
  CHECK(has(said("  r fires at over\n  wait 0.2\n  k dies gibbed from r\n", &traced),
            "k dies from r, but the shot passes "));
  CHECK(has(traced, "0:01.20  k dies from r, but the shot passes "));
  CHECK(has(traced, "`r fires at k`"));
  // It hit him, and so long before that it is not what he dies of.
  CHECK(has(said("  r fires at k\n  wait 3\n  k dies from r\n"), "who shot nothing at them"));
  CHECK(has(said("  k dies from r\n"), "who shot nothing at them"));
}

TEST(a_shot_that_hits_is_not) {
  for (const char* lines :
       {"  r fires at k\n  wait 0.2\n  k dies from r\n",
        "  k dies from r meanwhile\n  r fires at k\n",
        // As he looks, with nobody named.
        "  r fires\n  k dies from r\n",
        // A miss and then a hit; and a slow world, in which the same second is four of the film's.
        "  r fires at over\n  wait 0.2\n  r fires at k\n  k dies from r\n",
        "  speed to 0.25\n  r fires at k\n  wait 3\n  k dies from r\n",
        // A rocket lands near enough, and what the film shows by itself is a shot too.
        "  r holds rocketlauncher\n  r fires at over\n  wait 0.4\n  k dies from r\n",
        "  effect explosion at k\n  k dies from r\n",
        "  effect rocket from r to k\n  k dies from r\n",
        // A blow from beside him.
        "  r appears at 360 200 0\n  k dies from r\n", "  k dies\n", "  k dies toward 90\n"}) {
    const std::string s = said(lines);
    CHECK_MSG(s.empty() || s.find("shot") == s.npos, s);
    CHECK_MSG(s.empty() || s[0] != '-', s);
  }
  CHECK(has(
      said("  r turns to far over 0.1\n  r looks at far\n  wait 1\n  r fires\n  k dies from r\n"),
      "but the shot passes "));
}
