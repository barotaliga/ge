// THE PRACTICE HALL: a made-up stage and a short film on it, for the lab and the tests, so the
// movie maker is tried with no game. Two rooms (x 0 to 640, y 0 to 400, a wall at x 320 with a
// door between y 160 and 240), a platform three steps up at the far end; a figure that stands,
// walks, runs, talks, waves and falls. Its one recording (`round.demo`, 20 s) is two players who
// chase each other round the hall, one of them teleported half way.
//
// ge:summary A made-up stage (two rooms, a door, steps, one figure) and a film for lab and tests
// ge:keywords movie practice stage fixture sample-film hall practice_stage practice_film
// ge:skill movie
// ge:test tests/movie_plan_test.cpp
#pragma once

#include <string_view>

#include "movie/film_map.hpp"
#include "movie/stage.hpp"

namespace ge::movie {

Stage practice_stage();
std::string_view practice_film();
// The same hall's frag movie: three cuts from the recording, slow motion, a player's own eyes.
std::string_view practice_cuts();
std::string_view practice_pages();  // title pages, transitions and credits
// The floor's height at a place of the engine's (x, height, z).
double practice_floor(double x, double z);
// The hall from above, for `movie_map`.
bool practice_above(const MapAsk& ask, overview::Picture& out);

}  // namespace ge::movie
