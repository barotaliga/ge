// What lies over a film's picture (engine/movie/words.hpp).
//
// ge:summary Tests: subtitles, titles, bars and the fade over a picture; the .srt
// ge:keywords test movie subtitles srt letterbox fade draw_over
// ge:skill movie testing
// ge:test tests/movie_words_test.cpp
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"
#include "movie/words.hpp"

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

int lit(const ge::lab::Picture& p, int y0, int y1) {
  int n = 0;
  for (int y = y0; y < y1; y++)
    for (int x = 0; x < p.width; x++) n += p.rgba[size_t(y * p.width + x) * 4] > 200;
  return n;
}

}  // namespace

TEST(bars_and_words_in_their_places) {
  mv::Moment m;
  const mv::Subtitle said{0, 2, "rook", "Did you hear that? It came from the far end of the hall.",
                          false};
  m.picture = 2.39;
  m.words = {&said};
  ge::lab::Picture p = ge::lab::create_picture(640, 360, {90, 90, 90});
  mv::draw_over(m, p);
  CHECK(p.rgba[0] == 0 && p.rgba[size_t(359 * 640) * 4] == 0);
  CHECK(lit(p, 46, 200) == 0 && lit(p, 220, 312) > 200 && lit(p, 316, 360) == 0);
  ge::lab::Picture bare = ge::lab::create_picture(640, 360, {90, 90, 90});
  mv::draw_over(m, bare, false);
  CHECK(lit(bare, 0, 360) == 0);
}

TEST(a_fade_darkens) {
  mv::Moment m;
  m.fade = 0.5;
  ge::lab::Picture p = ge::lab::create_picture(64, 36, {200, 200, 200});
  mv::draw_over(m, p);
  CHECK(p.rgba[0] > 80 && p.rgba[0] < 170);
}

TEST(the_words_as_a_file) {
  mv::Plan p;
  CHECK(planned(
      "map hall\nactor r figure guard at 0 0 0\ncamera c at 9 9 9\nscene \"s\"\n  cut to c\n"
      "  wait 61.5\n  r says \"Hello.\" for 2\n  r says \"Bye.\" for 1\n",
      p));
  const std::string all = mv::srt_text(p);
  CHECK(all.starts_with("1\n00:01:01,500 --> "));
  CHECK(all.find("\n2\n") != all.npos && all.find("Bye.") != all.npos);
  CHECK(mv::srt_text(p, 61, 62).starts_with("1\n00:00:00,500 --> 00:00:01,000\nHello."));
}
