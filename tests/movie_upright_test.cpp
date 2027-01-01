// A film for a phone (engine/movie/lens.hpp, script.hpp's `upright`).
//
// ge:summary Tests: only upright and only wide lines, the turned lens, two in one shot, the words
// ge:keywords test movie upright only wide lens subtitles title phone
// ge:skill movie testing
// ge:test tests/movie_upright_test.cpp
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/film.hpp"
#include "movie/lens.hpp"
#include "movie/practice.hpp"
#include "movie/trace.hpp"
#include "movie/words.hpp"

namespace mv = ge::movie;

namespace {

const std::string kHead =
    "map hall\nactor r figure guard at 300 120 0\nactor k figure guard at 300 300 0\n"
    "camera c at 100 210 50 looks at r and k lens 35\n";

bool planned(const std::string& text, mv::Plan& plan, bool upright, std::string* says = nullptr) {
  mv::Script script;
  std::vector<mv::Problem> problems;
  const bool ok = mv::read_script(text, script, problems, upright) &&
                  mv::make_plan(script, mv::practice_stage(), plan, problems);
  if (says) *says = mv::problem_text(problems);
  return ok;
}
double half(const mv::Moment& m) { return std::tan(m.pose.fov_y / 2); }
// The rows and columns with something bright in them.
struct Lit {
  int x0 = 1 << 20, x1 = -1, y0 = 1 << 20, y1 = -1;
};
Lit lit(const ge::lab::Picture& p, int from = 200) {
  Lit l;
  for (int y = 0; y < p.height; y++)
    for (int x = 0; x < p.width; x++)
      if (p.rgba[size_t(y * p.width + x) * 4] > from)
        l.x0 = std::min(l.x0, x), l.x1 = std::max(l.x1, x), l.y0 = std::min(l.y0, y),
        l.y1 = std::max(l.y1, y);
  return l;
}

}  // namespace

TEST(lines_for_one_shape_only) {
  const std::string film = kHead +
                           "only upright camera d at 200 120 50 looks at r\nscene \"s\"\n"
                           "  only wide cut to c\n  only upright cut to d\n  wait 2\n";
  mv::Plan wide, up;
  std::string says;
  CHECK_MSG(planned(film, wide, false, &says), says);
  CHECK_MSG(planned(film, up, true, &says), says);
  CHECK(wide.cameras.size() == 1 && up.cameras.size() == 2);
  CHECK(mv::moment_at(wide, 1).camera == 0 && mv::moment_at(up, 1).camera == 1);
  CHECK(wide.script.shaped && up.script.shaped);
  CHECK(!planned(kHead + "scene \"s\"\n  only tall cut to c\n", up, true, &says));
  CHECK(says.find("followed by upright or wide") != says.npos);
  CHECK(!planned(kHead + "scene \"s\"\n  only upright together\n  end\n", up, true, &says));
  CHECK(says.find("whole by itself") != says.npos);
}

TEST(the_lens_is_turned_and_two_stay_in_the_picture) {
  const std::string one = kHead + "camera e at 100 120 50 looks at r lens 35\n";
  mv::Plan wide, up;
  CHECK(planned(one + "scene \"s\"\n  cut to e\n  wait 1\n  cut to c\n  wait 1\n", wide, false));
  CHECK(planned(one + "scene \"s\"\n  cut to e\n  wait 1\n  cut to c\n  wait 1\n", up, true));
  const mv::Moment w = mv::moment_at(wide, 0.5), u = mv::moment_at(up, 0.5);
  CHECK(std::fabs(half(u) / half(w) - 16.0 / 9) < 1e-6);
  // The same glass: its focal length, and so what is out of focus.
  CHECK(std::fabs(u.lens.mm - w.lens.mm) < 1e-6);
  CHECK(u.picture > 0.56 && u.picture < 0.57);
  const mv::Moment two = mv::moment_at(up, 1.5);
  CHECK(half(two) > half(u));
  for (const mv::ActorMoment& a : two.actors) {
    const mv::InLens is = mv::seen_by(two.pose, a.pos);
    CHECK(std::fabs(is.side) / is.deep < half(two) * 9 / 16);
  }
}

TEST(words_keep_clear_of_the_sites_buttons) {
  mv::Moment m;
  m.picture = 0.5625;
  const mv::Subtitle said{0, 2, "rook", "Did you hear that? It came from the far end of the hall."};
  m.words = {&said};
  ge::lab::Picture p = ge::lab::create_picture(540, 960, {60, 60, 60});
  mv::draw_over(m, p);
  Lit l = lit(p);
  CHECK(l.x0 >= 540 * 0.17 && l.x1 <= 540 * 0.83 && l.y1 <= 960 * 0.67 && l.y0 > 960 * 0.4);
  mv::Plan plan;
  CHECK(planned(kHead +
                    "page \"p\" over black\n  title \"A VERY LONG TITLE THAT GOES ON\" at 0.5 0 "
                    "size 0.2 comes at once goes at once for 2\n",
                plan, true));
  p = ge::lab::create_picture(540, 960, {0, 0, 0});
  mv::draw_over(mv::moment_at(plan, 1), p);
  l = lit(p);
  CHECK(l.x1 > 0 && l.x0 >= 540 * 0.05 && l.x1 <= 540 * 0.95);
  mv::FilmOptions o;
  CHECK(mv::read_film_size("upright", o) && o.width == 1080 && o.height == 1920 && o.fps == 60);
  CHECK(o.upright());
}

TEST(credits_stand_under_each_other_when_upright) {
  const std::string text = kHead +
                           "page \"p\" over black\n  credits over 4 size 0.075\n    \"The thing in "
                           "the dark\" \"an ogre\"\n  end\n";
  const auto rows = [&](bool upright) {
    mv::Plan plan;
    CHECK(planned(text, plan, upright));
    ge::lab::Picture p = upright ? ge::lab::create_picture(540, 960, {0, 0, 0})
                                 : ge::lab::create_picture(960, 540, {0, 0, 0});
    mv::draw_over(mv::moment_at(plan, 2), p);
    const Lit l = lit(p, 120);
    CHECK(l.x1 > 0);
    return l.y1 - l.y0;
  };
  // 0.075 of a width of 540 is a letter 40 high; two rows of it, as large as the wide film's.
  CHECK(rows(true) > 1.7 * rows(false));
}

TEST(someone_who_speaks_outside_it_is_named) {
  const std::string film = kHead +
                           "camera e at 100 120 50 looks at r lens 20\nscene \"s\"\n  cut to e\n"
                           "  k says \"Here I am.\" for 2\n";
  const auto traced = [&](bool upright) {
    mv::Plan plan;
    if (!planned(film, plan, upright)) return std::string("it does not plan");
    mv::Trace t(plan, 0, plan.seconds);
    while (!t.finished()) t.next();
    return t.summary();
  };
  CHECK(traced(false).find("outside") == std::string::npos);
  CHECK_MSG(traced(true).find("k speaks outside the upright picture") != std::string::npos,
            traced(true));
}
