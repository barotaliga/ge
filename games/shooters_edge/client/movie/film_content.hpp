// THE FILES A FILM IS DRAWN FROM (docs/hub.md § Movies), named for a page that is sent only those:
// what its recordings draw (demos/demo_content.hpp), the level of its own scenes, its figures with
// what they carry, fire and come apart into, and every file the film names as the game's.
//
// - **The game** is the one the film's `game` line says, by the demo metadata standard's names
//   ("quake3") or ours; with no such line, that of its first recording; with none of those, the
//   first that has its map.
// - **The level** of its own scenes is set up here (record_set.hpp) and comes along made
//   (`set_file`): the page has no server to do it with. It holds where things stand and none of
//   the game's files.
// - **Guests** (film_guests.hpp): a figure, a weapon, an effect or a file of another game's is that
//   game's, each in a list of its own. A game is asked only when the film names something its own
//   has not.
//
// ge:summary The content paths a .ges film needs of its game, and its level set up beforehand
// ge:keywords film_needs film_files guest-files film content
// ge:keywords hub-film gesz content-pack set_file game-of-film
// ge:skill movie net shooter
// ge:test tests/shooters_edge_film_content_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "movie/pack.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/movie/record_set.hpp"

namespace shooters_edge::client {

// A game's files and where they were opened, for its server.
struct FilmSource {
  const SearchPath* files = nullptr;
  std::string basedir = {};
};

struct FilmNeeds {
  std::string game;                // its module's id
  std::vector<std::string> names;  // as `demo_files` names them
  // Files made for the film, by the name the page finds them under.
  std::vector<std::pair<std::string, std::vector<uint8_t>>> made;
  // What it takes of each other game, the one its bare names are looked for in first at the front.
  struct Guest {
    std::string game;
    std::vector<std::string> names;
  };
  std::vector<Guest> guests;
};

// What `film` needs. `source`: a game's files by its id, null when they are not here. `set`: how a
// level is set up. False with the reason in a visitor's words.
bool film_needs(const ge::movie::FilmFiles& film,
                const std::function<const FilmSource*(std::string_view game)>& source,
                FilmNeeds& out, std::string& error, decltype(&record_set) set = record_set);

}  // namespace shooters_edge::client
