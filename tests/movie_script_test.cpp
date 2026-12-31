// The film's text file (engine/movie/script.hpp).
//
// ge:summary Tests: .ges lines read into marks, actors, cameras and directions; bad lines named
// ge:keywords test movie script ges parse problems
// ge:skill movie testing
// ge:test tests/movie_script_test.cpp
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/practice.hpp"
#include "movie/script.hpp"

namespace mv = ge::movie;

TEST(the_whole_film_reads) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK(mv::read_script(mv::practice_film(), s, problems));
  CHECK(problems.empty());
  CHECK(s.title == "Night watch" && s.game == "practice" && s.map == "hall");
  CHECK(std::fabs(s.picture - 2.39) < 1e-9);
  CHECK(s.marks.size() == 4 && s.actors.size() == 3 && s.cameras.size() == 4);
  CHECK(s.actors[2].prop && s.cameras[1].lens.mm == 50 && s.cameras[1].lens.aperture == 2);
  CHECK(s.cameras[2].follows == "rook" && s.cameras[2].behind == 110);
}

TEST(a_recording_and_its_stretches) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK(mv::read_script(mv::practice_cuts(), s, problems));
  CHECK(s.demos.size() == 1 && s.demos[0].file == "round.demo");
  CHECK(s.scenes.size() == 3 && s.scenes[1].from == 12 && s.scenes[1].to == 15);
  CHECK(s.scenes[2].speed == 0.5);
  CHECK(s.scenes[0].directions[2].eyes && s.scenes[0].directions[2].at == 2);
  CHECK(s.scenes[0].directions[3].on == 5);
}

TEST(every_bad_line_is_named) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK(
      !mv::read_script("movie \"x\"\nmark a 1 2\nactor b figure guard at nowhere\n"
                       "scene \"s\"\n  b jumbles\n  wait soon\n",
                       s, problems));
  bool two = false, five = false, six = false;
  for (const mv::Problem& p : problems) {
    two |= p.line == 2, five |= p.line == 5, six |= p.line == 6;
    CHECK(!p.what.empty());
  }
  CHECK(two && five && six);
}

TEST(times) {
  CHECK(mv::read_time("1:02.5") == 62.5);
  CHECK(mv::read_time("7") == 7);
  CHECK(mv::read_time("soon") < 0);
}

TEST(a_scene_brings_its_own_camera_and_config) {
  mv::Script s;
  std::vector<mv::Problem> problems;
  CHECK(mv::read_script(
      "demo d x.demo\nconfig film.cfg\nscene \"a\" from d 0:10 to 0:14\n"
      "  config old.cfg\n  camera near at 0 0 0 lens 85\n  cut to near\n"
      "scene \"b\" from d 0:10 to 0:14\n  camera far at 9 9 9 lens 20\n  cut to far\n",
      s, problems));
  CHECK(s.cameras.size() == 2 && s.cameras[1].lens.mm == 20);
  CHECK(s.looks.size() == 1 && s.scenes[0].looks.size() == 1 && s.scenes[1].looks.empty());
  CHECK(s.scenes[0].from == s.scenes[1].from);
}
