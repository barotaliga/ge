// Quake II's figures, weapons and effects for films (q2_film.cpp).
//
// ge:summary Quake II's table for films: q2_film_cast, its client module's film_cast
// ge:keywords q2 film cast q2_film_cast movie
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <string>

#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/figures/guest_model.hpp"

namespace shooters_edge::client {

struct FilmCast;  // client/movie/film_cast.hpp
void q2_film_cast(FilmCast& cast);
// One of its models in its own colours for another game's window (ClientModule::open_guest).
bool q2_open_guest(const ge::classic::content::SearchPath& files, const GuestLook& look,
                   const std::string& file, ge::classic::content::OpenedModel& out,
                   std::string& error);

}  // namespace shooters_edge::client
