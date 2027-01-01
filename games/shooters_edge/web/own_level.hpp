// A FILM'S LEVEL MADE IN THE PAGE (docs/hub.md § Movies): a film's own scenes are staged on its map
// set up empty. A hub that holds the map sends that level recorded (client/movie/record_set.hpp);
// one that sends only free files has no map to make it from, so the page makes it out of the
// visitor's own copy, by the game's own server run for a moment in the page. Only the build with
// that server has it (`shooters_edge_play`, SE_WEB_PLAY).
//
// ge:summary A staged film's empty level taken from the film's files, or made in the page by its server
// ge:keywords own-level web film record_set free-hub visitor-files staged-scene page-server
// ge:skill movie net
// ge:test tests/shooters_edge_film_content_test.cpp
#pragma once

#include <string>

#include "shooters_edge/client/content/files.hpp"

namespace shooters_edge::web {

// Where the levels are made from, for as long as the page runs.
void own_level_files(const client::SearchPath& files);

// `FilmGame`'s way to a level (the arguments are `client::record_set`'s): the recording sent with
// the film, or one made from the map in `own_level_files`, written under `basedir`.
bool own_level(const std::string& game, const std::string& basedir, const std::string& folder,
               const std::string& map, const std::string& file, std::string& error);

}  // namespace shooters_edge::web
