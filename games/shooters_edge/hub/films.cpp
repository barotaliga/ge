// A film's files out of the hub's games (films.hpp).
//
// ge:summary The hub's search paths and installs handed to the film's own list of files
// ge:keywords hub films hub_film_files film_needs install basedir
// ge:skill net movie
// ge:test tests/shooters_edge_film_content_test.cpp
#include "shooters_edge/hub/films.hpp"

#include <map>
#include <string_view>
#include <utility>

#include "shooters_edge/client/movie/film_content.hpp"
#include "shooters_edge/hub/installs.hpp"

namespace shooters_edge::hub {

bool hub_film_files(const ge::hub::FilmAsk& ask, std::vector<ge::hub::FilmShare>& needs,
                    std::string& error) {
  struct Game {
    client::SearchPath files;
    client::FilmSource source;
  };
  std::map<std::string, Game, std::less<>> asked;
  const auto source = [&](std::string_view id) -> const client::FilmSource* {
    const ge::vfs::SearchPath* const files = ask.files(id);
    if (files == nullptr) return nullptr;
    Game& g = asked[std::string(id)];
    g.files.vfs = *files;
    g.source = {.files = &g.files, .basedir = hub_install(ask.content, id)};
    return &g.source;
  };
  client::FilmNeeds film;
  if (!client::film_needs(ask.film, source, film, error)) return false;
  ge::hub::FilmShare share{.game = film.game, .names = std::move(film.names), .made = {}};
  for (auto& [name, bytes] : film.made) share.made.push_back({name, std::move(bytes)});
  needs.push_back(std::move(share));
  for (client::FilmNeeds::Guest& g : film.guests)
    needs.push_back({.game = std::move(g.game), .names = std::move(g.names), .made = {}});
  return true;
}

}  // namespace shooters_edge::hub
