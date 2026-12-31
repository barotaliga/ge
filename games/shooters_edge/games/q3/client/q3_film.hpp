// Quake III Arena's figures, weapons and effects for films (q3_film.cpp).
//
// ge:summary Quake III Arena's table for films: q3_film_cast, its client module's film_cast
// ge:keywords q3 film cast q3_film_cast movie
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

namespace shooters_edge::client {

struct FilmCast;  // client/movie/film_cast.hpp
void q3_film_cast(FilmCast& cast);

}  // namespace shooters_edge::client
