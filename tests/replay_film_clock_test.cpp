// The film's clock (engine/replay/film_clock.hpp): the ask's refusals, the GIF by its ending, the
// timeline's steps, picture times, samples and the GIF's delay.
//
// ge:summary Tests: film refusals, the timeline, picture times, samples, GIF delay
// ge:keywords test replay film timeline sample gif refusal
// ge:skill replay testing
// ge:test tests/replay_film_clock_test.cpp
#include "check.hpp"
#include "replay/film_clock.hpp"

namespace gr = ge::replay;

TEST(the_default_ask_is_filmed) { CHECK(gr::film_refusal(gr::FilmOptions{}).empty()); }

TEST(an_odd_size_or_no_rate_is_refused_naming_the_ask) {
  gr::FilmOptions o;
  o.shape.width = 641;
  CHECK(gr::film_refusal(o).find("641x720 at 30") != std::string::npos);
  o.shape.width = 640;
  o.shape.rate = 0;
  CHECK(!gr::film_refusal(o).empty());
  o.shape.rate = 29.97;
  CHECK(gr::film_refusal(o).empty());
  o.shape.height = 0;
  CHECK(gr::film_refusal(o).find("at 29.97 frames") != std::string::npos);
}

TEST(a_gif_by_its_flag_or_its_ending_must_be_sixteen_wide) {
  gr::FilmOptions o;
  CHECK(!gr::films_gif(o));
  o.out.file = "duel.gif";
  CHECK(gr::films_gif(o));
  o.gif_columns = 8;
  CHECK(gr::film_refusal(o).find("8 was asked") != std::string::npos);
  o.out.file = "duel.webm";
  CHECK(gr::film_refusal(o).empty());
  o.gif = true;
  CHECK(!gr::film_refusal(o).empty());
}

TEST(the_timeline_grows_by_each_frames_step_held_to_a_quarter_second) {
  gr::FilmTimeline t;
  CHECK(t.read(10.0, false) == 0);  // nothing before it
  CHECK(t.read(10.1, false) > 0.0999);
  CHECK(t.read(14.0, false) == gr::kLongestFilmStep);  // a stall
  CHECK(t.read(13.0, false) == 0);                     // time going back moves nothing
  CHECK(t.read(0.2, true) == 0);                       // a new level's clock starts over
  CHECK(t.read(0.3, false) > 0.0999);
  CHECK(t.reads() == 6);
  CHECK(t.at() > 0.449 && t.at() < 0.451);
}

TEST(pictures_and_samples_fall_on_the_clip_clock) {
  CHECK(gr::picture_time(2, 15, 30) == 2.5);
  CHECK(gr::film_sample(2.5, 2, 48000) == 24000);
  CHECK(gr::film_sample(2.00001, 2, 48000) == 0);
  CHECK(gr::film_sample(2.00002, 2, 48000) == 1);
}

TEST(a_gif_shows_each_picture_at_least_two_hundredths) {
  CHECK(gr::gif_frame_hundredths(30) == 3);
  CHECK(gr::gif_frame_hundredths(10) == 10);
  CHECK(gr::gif_frame_hundredths(60) == 2);
  CHECK(gr::gif_frame_hundredths(120) == 2);
}
