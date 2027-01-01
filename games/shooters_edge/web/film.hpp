// A FILM ON THE HUB'S PAGE (docs/hub.md § Movies, docs/movies.md): the web viewer's `--film=<url>`
// mode. The film's pack is fetched whole and played by the player the window uses
// (client/movie/film_player.hpp): its recordings and its own scenes drawn live by the game, from
// the files the hub found it needs, the levels of its own scenes set up by the hub and sent along
// (client/movie/film_content.hpp). Watched like a video: the play bar comes with the pointer and
// while the film is held, Space or K holds it and lets it go on, Left and Right skip five seconds,
// Home starts it over. At its end it is held on its last picture, and playing it again starts it
// from the beginning.
//
// The film's own look (`set gamma 0.75`) is worn over the visitor's settings, as in the window.
//
// ge:summary The web viewer's film mode: a .gesz fetched and played on the canvas, with a play bar
// ge:keywords web film movie gesz play-bar hub-movies film_in_page watch-a-film
// ge:skill net movie shooter
#pragma once

#include "shooters_edge/client/content/files.hpp"
#include "web/viewer_args.hpp"

namespace shooters_edge::web {

// The film at `args.film` played from `files` on `canvas` until the page closes; 1 with the page's
// line said when it cannot be.
int film_in_page(const ge::web::ViewerArgs& args, const client::SearchPath& files,
                 const char* canvas);

}  // namespace shooters_edge::web
