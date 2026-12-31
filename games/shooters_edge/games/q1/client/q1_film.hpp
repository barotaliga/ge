// Quake's figures, weapons and effects for films (q1_film.cpp).
//
// ge:summary Quake's table for films: q1_film_cast, its client module's film_cast
// ge:keywords q1 film cast q1_film_cast movie
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

namespace shooters_edge::client {

struct FilmCast;  // client/movie/film_cast.hpp
void q1_film_cast(FilmCast& cast);

}  // namespace shooters_edge::client
