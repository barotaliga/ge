// A FILM DRAWN IN THE PAGE (docs/hub.md § Movies): the visitor is sent the film's whole pack
// (live_films.hpp) and the files its games need (content.hpp's `film_content`), and the game's own
// viewer plays it on the page's canvas (`--film=`, web/viewer_args.hpp). The page's place for it,
// as the Demo page has its own.
//
// ge:summary The place on a movie's page where the game draws the film live
// ge:keywords hub movies film_stage film-page live-film web-viewer ges gesz
// ge:skill net movie
// ge:test tests/hub_live_films_test.cpp
#pragma once

#include <string>

#include "hub/film_packs.hpp"
#include "hub/live_films.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

struct FilmStage {
  std::string html;
  int refresh_s = 0;   // > 0: the files are still coming, the page asks again after this
  bool draws = false;  // the film is drawn, or will be
  std::string why;     // ... else the reason, HTML
};
// `url`: the film's pack on this hub.
FilmStage film_stage(const Site& site, const HubSpec& spec, const LiveFilm& film,
                     const std::string& url, FilmPacks& packs);

}  // namespace ge::hub
