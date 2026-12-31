// Return to Castle Wolfenstein's figures, weapons and effects for films (rtcw_film.cpp).
//
// ge:summary Return to Castle Wolfenstein's table for films: rtcw_film_cast, its module's film_cast
// ge:keywords rtcw film cast rtcw_film_cast movie
// ge:skill shooter replay
// ge:test tests/rtcw_film_test.cpp
#pragma once

namespace shooters_edge::client {

struct FilmCast;  // client/movie/film_cast.hpp
void rtcw_film_cast(FilmCast& cast);

}  // namespace shooters_edge::client
