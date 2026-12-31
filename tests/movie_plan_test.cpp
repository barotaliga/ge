// A film's lines put on the clock (engine/movie/plan.hpp).
//
// ge:summary Tests: when a film's lines happen: walks through a door, speech, a recording's scenes
// ge:keywords test movie plan timeline shots subtitles stretch
// ge:skill movie testing
// ge:test tests/movie_plan_test.cpp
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

}  // namespace

TEST(one_thing_after_another) {
  mv::Plan p;
  CHECK(
      planned("map hall\nmark a 100 200 0\nmark b 400 200 0\nactor r figure guard at a\n"
              "camera c at a looks at r\nscene \"s\"\n  cut to c\n  r walks to b\n"
              "  wait 1\n  title \"END\" for 2\n",
              p));
  // 300 units at a walk of 80, then the wait and the title.
  CHECK(p.seconds > 3.75 + 3 && p.seconds < 3.75 + 3 + 1);
  CHECK(p.subtitles.size() == 1 && p.subtitles[0].title);
  CHECK(std::abs(p.subtitles[0].from_s - (p.seconds - 2)) < 1e-6);
}

TEST(a_long_line_is_cut_into_readable_pieces) {
  mv::Plan p;
  CHECK(planned(mv::practice_film(), p));
  int spoken = 0;
  for (const mv::Subtitle& s : p.subtitles) {
    CHECK(s.text.size() <= mv::kSubtitleLetters);
    CHECK(s.to_s > s.from_s);
    spoken += !s.title;
  }
  CHECK(spoken >= 3);  // the second line is over one piece
  CHECK(p.sounds.size() == 1 && p.sounds[0].kind == mv::SoundCue::Kind::voice);
  CHECK(p.happenings.size() == 2);
}

TEST(a_scene_of_a_recording_lasts_its_stretch) {
  mv::Plan p;
  CHECK(planned(mv::practice_cuts(), p));
  CHECK(p.stretches.size() == 3 && p.scenes.size() == 3);
  CHECK(std::abs(p.scenes[1].from_s - 4) < 1e-6);              // 0:02 to 0:06 as it was
  CHECK(std::abs(p.seconds - p.scenes[2].from_s - 4) < 1e-6);  // two seconds at half speed
  const mv::Stretch& slow = p.stretches[1];
  CHECK(std::abs(slow.at(slow.to_s) - 15) < 1e-6);
  CHECK(slow.to_s - slow.from_s > 3.5);  // slowed for a while
  for (int i = 48; i <= 60; i++) {
    const double at = i / 4.0;
    CHECK(std::abs(slow.at(slow.film(at)) - at) < 1e-6);
  }
}

TEST(what_the_game_lacks_is_said) {
  mv::Plan p;
  std::string says;
  CHECK(!planned(
      "map hall\nactor r figure ghost at 0 0 0\ncamera c at 9 9 9\nscene \"s\"\n  cut to c\n", p,
      &says));
  CHECK(says.find("line 2") != says.npos && says.find("ghost") != says.npos);
  mv::Plan q;
  CHECK(!planned("demo d gone.demo\ncamera c at 9 9 9\nscene \"s\" from d 0 to 5\n  cut to c\n", q,
                 &says));
  CHECK(says.find("there is no such file") != says.npos);
}
