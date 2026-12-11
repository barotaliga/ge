// A map's films (games/shooters_edge/client/world_films.hpp): the frame a film shows by the clock,
// stepped forward and from its start again, looping once its length is known; the first frame as
// a picture for the material scene; the films' folder for a bare name.
//
// ge:summary Tests a map's films: the frame by the clock, the steps, the loop, the first frame
// ge:keywords test world-films videomap roq step_film film_frame_at film_first_frame loop
// ge:skill render classic
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/roq.hpp"
#include "shooters_edge/client/world_films.hpp"

namespace {

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;

// A film of `frames` 16 by 16 pictures at 10 a second, picture k all of cell k.
std::vector<uint8_t> film_of(int frames) {
  std::vector<cc::RoqCell> cells(static_cast<size_t>(frames));
  for (size_t k = 0; k < cells.size(); ++k) cells[k].luma.fill(uint8_t(40 * k + 20));
  std::vector<std::vector<uint8_t>> pictures;
  pictures.reserve(static_cast<size_t>(frames));
  for (int k = 0; k < frames; ++k) pictures.emplace_back(size_t{8} * 8, uint8_t(k));
  return cc::write_roq(16, 16, 10, cells, pictures, 0, {});
}

cl::WorldFilm opened(int frames) {
  cl::WorldFilm film;
  film.name = "screen.roq";
  film.store = film_of(frames);
  std::string error;
  CHECK_MSG(cc::open_roq(film.store, film.name, &film.roq, &error), error);
  return film;
}

}  // namespace

TEST(a_film_steps_to_the_clocks_frame_and_loops_once_it_knows_its_length) {
  cl::WorldFilm film = opened(4);
  CHECK(cl::film_frame_at(film, 0) == 0 && cl::film_frame_at(film, 0.25) == 2);
  CHECK(cl::step_film(film, 2) && film.shown == 2 && film.count == 0);
  const uint8_t third = film.frame.rgba[0];
  // Back: from its start again, to the same picture.
  CHECK(cl::step_film(film, 1) && film.shown == 1);
  CHECK(cl::step_film(film, 2) && film.frame.rgba[0] == third);
  // Past its end it learns its length and loops: frame 6 of a four-frame film is its third.
  CHECK(cl::step_film(film, 6) && film.count == 4 && film.shown == 2);
  CHECK(film.frame.rgba[0] == third);
  CHECK(cl::film_frame_at(film, 0.65) == 2);  // 6.5 frames in: the third again
}

TEST(a_bare_films_name_lies_in_the_films_folder_and_a_damaged_one_stays_still) {
  CHECK(cl::film_path("mpteam1.roq") == "video/mpteam1.roq");
  CHECK(cl::film_path("video/x.roq") == "video/x.roq");
  cl::WorldFilm film = opened(2);
  film.broken = true;
  CHECK(!cl::step_film(film, 1) && film.shown == -1);
}
