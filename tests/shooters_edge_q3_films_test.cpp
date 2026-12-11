// A hosted module's films (games/shooters_edge/q3/client/q3_films.hpp): the films' folder for a
// bare name, one handle a name, 30 pictures a second by the wall clock, a looping film starting
// over, another ending, a stop freeing its slot, the square drawn scaled to the real screen.
//
// ge:summary Tests a hosted module's films: names, handles, the clock, loops, ends, the square
// ge:keywords test q3 film cinematic roq q3_film_play q3_film_run film_call menu-film
// ge:skill progs shooter ui
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/roq.hpp"
#include "shooters_edge/q3/client/q3_films.hpp"
#include "shooters_edge/q3/client/q3_screen_module.hpp"

namespace {

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;

constexpr int kFrames = 4;

// A film of four 16 by 16 pictures, picture k all of cell k.
std::string film_bytes() {
  std::vector<cc::RoqCell> cells(kFrames);
  for (size_t k = 0; k < cells.size(); ++k) cells[k].luma.fill(uint8_t(40 * k + 20));
  std::vector<std::vector<uint8_t>> pictures;
  pictures.reserve(kFrames);
  for (int k = 0; k < kFrames; ++k) pictures.emplace_back(size_t{8} * 8, uint8_t(k));
  const std::vector<uint8_t> bytes = cc::write_roq(16, 16, 30, cells, pictures, 0, {});
  return {bytes.begin(), bytes.end()};
}

// Reads only `video/intro.roq` and `ui/assets/team.roq`.
cl::Q3FilmRead files() {
  return [](std::string_view path, std::string& bytes) {
    if (path != "video/intro.roq" && path != "ui/assets/team.roq") return false;
    bytes = film_bytes();
    return true;
  };
}

// The red of picture k.
uint8_t red_of(int k) { return cc::roq_colour(uint8_t(40 * k + 20), 128, 128)[0]; }

uint8_t shown_red(const cl::Q3Films& films, int32_t handle) {
  const ge::ui::Image* image = cl::q3_film_picture(films, handle);
  CHECK(image != nullptr);
  return image != nullptr ? image->rgba[0] : 0;
}

}  // namespace

TEST(a_bare_name_lies_in_the_films_folder_and_a_name_opens_one_handle) {
  CHECK(cl::q3_film_path("intro.roq") == "video/intro.roq");
  CHECK(cl::q3_film_path("ui/assets/team.roq") == "ui/assets/team.roq");
  cl::Q3Films films;
  const int32_t a = cl::q3_film_play(films, files(), "intro.roq", 0, 0, 640, 480, 10, 0);
  CHECK(a == 0);
  CHECK(cl::q3_film_play(films, files(), "intro.roq", 0, 0, 1, 1, 10, 500) == a);
  CHECK(cl::q3_film_play(films, files(), "ui/assets/team.roq", 0, 0, 1, 1, 10, 0) == 1);
  CHECK(cl::q3_film_play(films, files(), "missing.roq", 0, 0, 1, 1, 10, 0) == -1);
  CHECK(cl::q3_film_picture(films, a) == nullptr);  // nothing run yet
  CHECK(cl::q3_film_stop(films, a) == cl::Q3FilmState::ended);
  CHECK(cl::q3_film_run(films, a, 0) == cl::Q3FilmState::ended);
  CHECK(cl::q3_film_play(films, files(), "ui/assets/team.roq", 0, 0, 1, 1, 10, 0) == 1);
}

TEST(a_film_runs_thirty_pictures_a_second_and_a_looping_one_starts_over) {
  cl::Q3Films films;
  const int32_t h =
      cl::q3_film_play(films, files(), "intro.roq", 0, 0, 640, 480, cl::kQ3FilmLoop, 1000);
  CHECK(cl::q3_film_run(films, h, 1000) == cl::Q3FilmState::playing);
  CHECK(shown_red(films, h) == red_of(0));
  CHECK(cl::q3_film_run(films, h, 1070) == cl::Q3FilmState::playing);  // picture 2
  CHECK(shown_red(films, h) == red_of(2));
  CHECK(cl::q3_film_run(films, h, 1100) == cl::Q3FilmState::playing);  // picture 3, the last
  CHECK(shown_red(films, h) == red_of(3));
  CHECK(cl::q3_film_run(films, h, 1140) == cl::Q3FilmState::playing);  // past it: from the start
  CHECK(shown_red(films, h) == red_of(0));
  CHECK(cl::q3_film_run(films, h, 1140 + 34) == cl::Q3FilmState::playing);
  CHECK(shown_red(films, h) == red_of(1));
}

TEST(a_film_that_does_not_loop_ends) {
  cl::Q3Films films;
  const int32_t h = cl::q3_film_play(films, files(), "intro.roq", 0, 0, 640, 480, 8, 0);
  CHECK(cl::q3_film_run(films, h, 100) == cl::Q3FilmState::playing);
  CHECK(cl::q3_film_run(films, h, 200) == cl::Q3FilmState::ended);
  CHECK(cl::q3_film_picture(films, h) == nullptr);
}

TEST(a_film_is_drawn_over_its_square_on_the_real_screen) {
  cl::Q3ScreenModule m;
  m.width = 1280, m.height = 960;
  m.host.read = files();
  cl::Q3CgameFrame frame;
  m.out = &frame;
  const int32_t h = cl::q3_film_play(m.films, m.host.read, "intro.roq", 0, 0, 1, 1, 10, 0);
  const int32_t place[] = {4, h, 390, 163, 250, 155};
  cl::q3screen::film_call(m, 4, place, 0);
  const int32_t draw[] = {3, h};
  cl::q3screen::film_call(m, 3, draw, 0);
  CHECK(frame.pictures.size() == 1);
  if (frame.pictures.empty()) return;
  const cl::Q3CgamePicture& p = frame.pictures[0];
  CHECK(p.film == h);
  CHECK(p.x == 780 && p.y == 326 && p.w == 500 && p.h == 310);
}
