// THE HUB'S FILMS THAT ARE DRAWN LIVE (docs/hub.md § Movies): a movie maker's `.ges`, a text file
// with its voices, music and recordings beside it, or the `.gesz` that holds all of it
// (movie/pack.hpp), found in the movies' one folder (movies.hpp). A visitor is sent the whole
// pack, and the game in the page draws the film from it (film_page.hpp).
//
// A `.ges` is packed here into `packs`, and again when it or a file it names changes; the folder
// itself is only read. A film that does not read is left out, its first wrong line said once. Of
// two under one name (`night.ges` and `night.gesz`) the one written last is the film.
//
// ge:summary The hub's .ges and .gesz films: found, a .ges packed, read for title, game and map
// ge:keywords hub movies films ges gesz live_films LiveFilm pack_film film-pack live-film
// ge:skill net movie
// ge:test tests/hub_live_films_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace ge::hub {

struct LiveFilm {
  std::string file;    // the pack on the disk (UTF-8); "" no film
  std::string source;  // the file in the folder
  int64_t size = 0;
  int64_t time_s = 0;                // when the newest file of it was last written
  std::string sha;                   // the pack's
  std::string title, by, game, map;  // as the film says ("" it does not)
};

struct LiveFilms {
  std::string packs;  // where a .ges's pack is kept ("" nowhere: only .gesz films)
  struct Seen {
    std::string stamp;                // every file's name, size and time when it was read
    std::vector<std::string> beside;  // the files it names
    LiveFilm film;
  };
  std::map<std::string, Seen> seen;  // by the source's name
};

// The films among `names` (files of `dir` ending .ges or .gesz), by name without the ending. One
// written less than `settle_s` ago is as it was at the last look. `said`: lines for the operator.
std::map<std::string, LiveFilm> live_films(LiveFilms& l, const std::filesystem::path& dir,
                                           const std::vector<std::string>& names, int64_t settle_s,
                                           int64_t now_s, std::vector<std::string>& said);

}  // namespace ge::hub
