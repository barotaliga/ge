// FILMS: the films in the `movies` folder, played or saved from the menu of every game.
//
// - FILMS lists every `.ges` and `.gesz` there, once each, in name order; one line says where to
// put
//   one when there is none.
// - A film picked opens its own page: played, saved as a video to upload, or saved for a video
//   editor. Each runs the console's command (movie_play, movie_save) and closes the menu; why a
//   film cannot play now (on someone else's server, under a competition's rules) is the command's
//   to say.
//
// ge:summary FILMS and one film's page in the menu: the movies folder listed, one played or saved
// ge:keywords films movies movie_play movie_save upload editor menu page ges gesz shooters-edge
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

inline constexpr std::string_view kFilmsPage = "films", kFilmPage = "film";

inline bool films_page(std::string_view page) { return page == kFilmsPage || page == kFilmPage; }

// The two pages' rows for a game's table.
std::span<const Entry> films_entries();

// The films' names, without their endings, in the `movies` folder of each of `con`'s folders.
std::vector<std::string> film_names(const ge::console::Console& con);

// FILMS' rows: one a film before its BACK, its id `film:<name>`.
void fill_films(ge::ui::Page& page, std::span<const std::string> names);

// One menu event on either page.
struct FilmsAnswer {
  bool ours = false;
  bool close = false;  // a film was started or is being saved: the menu goes
};
FilmsAnswer films_event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, ge::console::Console& con);

}  // namespace shooters_edge::menu
