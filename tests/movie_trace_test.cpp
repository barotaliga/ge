// A film in numbers (engine/movie/trace.hpp): what looks wrong is named, what is asked for is not.
//
// ge:summary Tests: movie_trace finds slides, leaps, flickers and skips, and lets the film's own be
// ge:keywords test movie trace fault slide leap flicker skip shake wall
// ge:skill movie debug testing
// ge:test tests/movie_trace_test.cpp
#include <cmath>
#include <functional>
#include <string>

#include "check.hpp"
#include "movie/practice.hpp"
#include "movie/trace.hpp"

namespace mv = ge::movie;

namespace {

constexpr const char* kFilm =
    "map hall\nactor r figure guard at 100 200 0\ncamera c at 100 100 50 looks at r lens 35\n"
    "scene \"s\"\n  cut to c\n  wait 3\n";

std::string traced(std::string_view film, const mv::DrawnAt& drawn = {},
                   const std::function<void(mv::Plan&)>& change = {}) {
  mv::Script script;
  std::vector<mv::Problem> problems;
  mv::Plan plan;
  if (!mv::read_script(film, script, problems) ||
      !mv::make_plan(script, mv::practice_stage(), plan, problems))
    return mv::problem_text(problems);
  if (change) change(plan);
  mv::Trace t(plan, 0, plan.seconds, drawn);
  while (!t.finished()) t.next();
  return t.summary();
}
bool has(const std::string& text, const char* part) {
  if (text.find(part) != std::string::npos) return true;
  printf("%s\n", text.c_str());
  return false;
}

// A runner of the game's at 200 units a second, and what goes wrong with it.
std::string runner(const std::function<bool(int i, mv::Drawn& d)>& wrong) {
  int i = -1;
  return traced(kFilm, [&, wrong](const mv::Moment& m, std::vector<mv::Drawn>& out) {
    i++;
    mv::Drawn d{"Ada", "guard.mdl", "run", {200 * m.t, 0, 0}, 1.5, 0, 0, i / 6 % 6, 0, 0, false};
    if (wrong(i, d)) out.push_back(d);
  });
}

}  // namespace

TEST(the_practice_films_look_right) {
  CHECK(has(traced(mv::practice_film()), "nothing looks wrong"));
  // Its chase begins with its back to a wall, and nothing else is amiss.
  const std::string cuts = traced(mv::practice_cuts());
  CHECK(has(cuts, ": 1 things") && has(cuts, "chase is pressed by a wall to 10%"));
}

TEST(shakes_and_sudden_moves_that_are_asked_for) {
  const std::string film =
      std::string(kFilm) + "  c shakes 0.8 for 0.7\n  c pushes in 40 over 0.3 suddenly\n  wait 1\n";
  CHECK(has(traced(film), "nothing looks wrong"));
}

TEST(a_runner_who_is_right_and_ones_who_are_not) {
  CHECK(has(runner([](int, mv::Drawn&) { return true; }), "nothing looks wrong"));
  CHECK(has(runner([](int, mv::Drawn& d) { return d.frame = 2, true; }),
            "Ada slides at 200 units a second on one frame in run"));
  CHECK(has(runner([](int i, mv::Drawn&) { return i < 60 || i > 62; }),
            "0:01.05  Ada is gone for 3 pictures"));
  CHECK(has(runner([](int i, mv::Drawn& d) { return d.pos.x += i < 90 ? 0 : 500, true; }),
            "0:01.50  Ada leaps 503 units in one picture"));
  CHECK(has(runner([](int i, mv::Drawn& d) {
              return d.pos.x += i < 90 ? 0 : 500, d.moved = i == 90, true;
            }),
            "nothing looks wrong"));
  CHECK(has(runner([](int i, mv::Drawn& d) { return d.frame = i / 6 % 2 * 9, true; }),
            "Ada skips 9 frames in run"));
}

TEST(a_camera_that_shakes_or_stands_in_a_wall) {
  // An actor who trembles takes a camera at its side along; walls are everywhere.
  const std::string shaken = traced(kFilm, {}, [](mv::Plan& p) {
    mv::CameraTrack& c = p.cameras[0];
    for (int i = 0; i < 40; i++) {
      mv::LensMove m;
      m.verb = mv::Verb::rise;
      m.from_s = 1 + i / 40.0, m.to_s = m.from_s + 0.01;
      m.amount = i % 2 ? 20 : -20;
      c.moves.push_back(m);
    }
  });
  CHECK(has(shaken, "0:01.00 to 0:02.0") && has(shaken, "  c shakes: "));
  const std::string walled = traced(
      kFilm, {}, [](mv::Plan& p) { p.stage.clear = [](auto&, auto&, auto*) { return 0.0; }; });
  CHECK(has(walled, "c stands in a wall"));
  // Only what lies farther off than a step is shut away: the lens is free and sees nobody.
  const std::string behind = traced(kFilm, {}, [](mv::Plan& p) {
    p.stage.clear = [](const auto& a, const auto& b, auto*) {
      return std::fabs(a.x - b.x) + std::fabs(a.z - b.z) > 20 ? 0.5 : 1.0;
    };
  });
  CHECK(has(behind, "is hidden from c by a wall"));
}

TEST(slow_motion_cuts_and_what_is_carried) {
  // A recording at 0.3 of its speed, then a later part of it: a pose of a tenth of a second stands
  // for a third of one, and nobody ran from one part to the other.
  const std::string film =
      "demo d round.demo\nplayer ada \"Ada\"\ncamera c at 420 40 120 looks at ada\n"
      "scene \"slow\" from d 2 to 3 at speed 0.3\n  cut to c\n"
      "scene \"late\" from d 12 to 14\n  cut to c\n";
  const auto game = [](int pose, bool carried) {
    return [=](const mv::Moment& m, std::vector<mv::Drawn>& out) {
      const double at = m.source.at_s;
      out.push_back({"body",
                     "guard.mdl",
                     "run",
                     {300 * at, 0, 0},
                     1.5,
                     0,
                     0,
                     pose < 0 ? int(at * 10) % 6 : pose,
                     0,
                     0,
                     false,
                     carried});
    };
  };
  CHECK(has(traced(film, game(-1, false)), "nothing looks wrong"));
  CHECK(has(traced(film, game(2, false)), "body slides at 300 units a second on one frame"));
  CHECK(has(traced(film, game(2, true)), "nothing looks wrong"));
}

TEST(someone_put_elsewhere_as_the_film_cuts) {
  const std::string film =
      std::string(kFilm) +
      "  r appears at 400 200 0\n  cut to c\n  wait 1\n  r jumps to 100 200 0\n"
      "  wait 1\n";
  // The game's own drawing of them goes there too, and says nothing of it.
  CHECK(has(traced(film,
                   [](const mv::Moment& m, std::vector<mv::Drawn>& out) {
                     mv::Drawn d;
                     d.name = "r", d.pos = m.actors[0].pos, d.yaw = m.actors[0].yaw;
                     out.push_back(d);
                   }),
            "nothing looks wrong"));
}

TEST(a_player_who_never_turns_is_found) {
  const std::string film =
      "demo d round.demo\nplayer ada \"Ada\"\ncamera c at 420 40 120 looks at ada\n"
      "scene \"s\" from d 2 to 6\n  cut to c\n";
  const auto game = [](bool turns) {
    return [=](const mv::Moment& m, std::vector<mv::Drawn>& out) {
      const mv::Taken k = mv::taken_at(m.source.footage->players[0], m.source.at_s);
      mv::Drawn d;
      d.name = "Ada", d.pos = k.pos, d.yaw = turns ? k.yaw : 0;
      out.push_back(d);
    };
  };
  CHECK(has(traced(film, game(false)), "Ada never turns"));
  CHECK(has(traced(film, game(true)), "nothing looks wrong"));
}

// A rocket over `kFilm`, `wrong` done to it; its flame six units behind it, pointing back.
std::string rocket(const std::function<void(int i, mv::Drawn& d)>& wrong) {
  int i = 0;
  return traced(kFilm, [&, wrong](const mv::Moment& m, std::vector<mv::Drawn>& out) {
    mv::Drawn d;
    d.name = "#37 missile", d.model = "missile.mdl";
    d.pos = {900 * m.t, 40, 0};
    d.tail = mv::Tail{{d.pos.x - 6, 40, 0}, -1.57, 0};
    wrong(i++, d);
    out.push_back(d);
  });
}

TEST(a_rocket_keeps_its_trail) {
  CHECK(has(rocket([](int, mv::Drawn&) {}), "nothing looks wrong"));
  // Drawn at every other picture's place.
  CHECK(has(rocket([](int i, mv::Drawn& d) { d.pos.x -= i % 2 * 14, d.tail->pos.x -= i % 2 * 14; }),
            "#37 missile goes by fits and starts"));
  // The rocket evenly, its trail by the recording's packets.
  CHECK(has(rocket([](int i, mv::Drawn& d) { d.tail->pos.x -= i % 2 * 14; }),
            "#37 missile does not keep its trail: that jumps 14 units against it"));
  CHECK(has(rocket([](int i, mv::Drawn& d) { d.tail->yaw += i == 20 ? 2.0 : 0; }),
            "#37 missile swings its flame 115 degrees in one picture"));
}
