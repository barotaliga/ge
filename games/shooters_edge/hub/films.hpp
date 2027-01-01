// THE HUB'S FILMS (docs/hub.md § Movies): what a film on the Movies page needs of its game, for the
// engine's hook (`HubSpec::film_files`): the film's own answer (client/movie/film_content.hpp) from
// the games this hub has, the level of its scenes set up by that game's server here.
//
// ge:summary The hub's answer to what files a film needs, out of the games this hub has
// ge:keywords hub movies films hub_film_files film_files film-share ges gesz content-pack
// ge:skill net movie
// ge:test tests/shooters_edge_film_content_test.cpp
#pragma once

#include <string>
#include <vector>

#include "hub/spec.hpp"

namespace shooters_edge::hub {

bool hub_film_files(const ge::hub::FilmAsk& ask, std::vector<ge::hub::FilmShare>& needs,
                    std::string& error);

}  // namespace shooters_edge::hub
