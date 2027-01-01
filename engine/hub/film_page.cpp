// The place where a film is drawn live (film_page.hpp).
//
// ge:summary A film's stage on its page: its files made ready, the viewer started on it
// ge:keywords hub movies film_stage viewer live-film map-gate
// ge:skill net movie
// ge:test tests/hub_live_films_test.cpp
#include "hub/film_page.hpp"

#include <vector>

#include "hub/content.hpp"
#include "hub/games.hpp"
#include "hub/map_backends.hpp"
#include "hub/page_parts.hpp"
#include "hub/picture_buttons.hpp"
#include "hub/waiting.hpp"
#include "hub/watch.hpp"

namespace ge::hub {

FilmStage film_stage(const Site& site, const HubSpec& spec, const LiveFilm& film,
                     const std::string& url) {
  FilmStage out;
  LoadingLook look{film.map, "", site.stills, nullptr, picture_tools(spec, save_glyph(url))};
  if (!spec.film_files || !viewer_built(site, spec)) {
    out.html = loading_stop(spec, look,
                            "This hub cannot draw films in the page yet. Save the film and play it "
                            "in the game.",
                            "");
    return out;
  }
  FilmContent content;
  std::string why;
  bool made = film_content(site, spec, film.sha, film.file, content, why);
  MapGate gate;
  if (made && !content.pack.missing_maps.empty()) {
    gate = map_gate(spec, content.game, content.pack.missing_maps);
    if (gate.state == MapWant::ready) {  // every map has come: the pack is made again with them
      content_forget_film(site, film.sha);
      made = film_content(site, spec, film.sha, film.file, content, why);
      gate = made && !content.pack.missing_maps.empty()
                 ? map_gate(spec, content.game, content.pack.missing_maps)
                 : MapGate{};
    }
  }
  if (!made && content.opening) {
    gate.state = MapWant::fetching;
    gate.html = "Opening the game's files...";
    gate.refresh_s = 1;
  }
  look.game = content.game;
  out.draws = true;
  if (gate.state == MapWant::fetching) {
    out.html = loading_wait(spec, look, {gate.html, gate.bytes, gate.total});
    out.refresh_s = gate.refresh_s;
    return out;
  }
  if (!made) {
    out.draws = false;
    out.html =
        loading_stop(spec, look, "The film cannot be drawn here: " + html_escape(why) + ".", "");
    return out;
  }
  if (gate.state != MapWant::ready) out.html = gate.html;
  std::vector<std::string> args = {"--film=" + url};
  if (several_games(site) && !content.game.empty()) args.push_back("--game=" + content.game);
  out.html += viewer_slot(site, spec, args, look, "", content_path(content.pack.sha));
  return out;
}

}  // namespace ge::hub
