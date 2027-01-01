// A LEVEL SET UP EMPTY for a film's own scenes (movie_set.hpp): the game's own server run on the
// map for `kSetS` with nobody in it, recorded to a file whose last frame is what stands there.
// Apart from the scenes, so that a program that only shows films (a hub's page) carries no server:
// there the recording comes with the film's files, under `set_file`, made by the hub.
//
// ge:summary What a map holds with nobody in it, recorded off the game's own server for a film
// ge:keywords record_set set_file empty-level film-set movie-set hub-film machinima
// ge:skill movie shooter
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <string>

namespace shooters_edge::client {

inline constexpr double kSetS = 1.5;  // the level's own time a set is recorded for

// The game's server run on `map` with nobody in it and recorded into `file`; `folder`: the mod's
// ("": the game's own). False with the reason in a player's words.
bool record_set(const std::string& game, const std::string& basedir, const std::string& folder,
                const std::string& map, const std::string& file, std::string& error);

// Where a set made already lies among the files a film came with.
inline std::string set_file(const std::string& map) { return "film-sets/" + map + ".ged"; }

}  // namespace shooters_edge::client
