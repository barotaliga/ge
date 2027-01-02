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
                     const std::string& url, FilmPacks& packs) {
  FilmStage out;
  LoadingLook look{film.map, "", site.stills, nullptr, picture_tools(spec, save_glyph(url))};
  if (!spec.film_files || !viewer_built(site, spec)) {
    out.why = "This hub cannot draw films in the page yet. Save the film and play it in the game.";
    return out;
  }
  FilmContent content;
  std::string why;
  FilmState state = packs.ask(site, spec, film, content, why);
  MapGate gate;
  if (state == FilmState::made && !content.pack.missing_maps.empty()) {
    gate = map_gate(spec, content.game, content.pack.missing_maps);
    if (gate.state == MapWant::ready) {  // every map has come: the pack is made again with them
      packs.again(site, film);
      state = packs.ask(site, spec, film, content, why);
      gate = {};
    }
  }
  if (state == FilmState::making) {
    gate.state = MapWant::fetching;
    gate.html = "Getting the film ready...";
    gate.refresh_s = 1;
  }
  look.game = content.game;
  out.draws = true;
  if (gate.state == MapWant::fetching) {
    out.html = loading_wait(spec, look, {gate.html, gate.bytes, gate.total});
    out.refresh_s = gate.refresh_s;
    return out;
  }
  if (state == FilmState::failed) {
    out.draws = false;
    out.why = "The film cannot be drawn here: " + html_escape(why) + ".";
    return out;
  }
  if (gate.state != MapWant::ready) out.html = gate.html;
  std::vector<std::string> args = {"--film=" + url};
  if (several_games(site) && !content.game.empty()) args.push_back("--game=" + content.game);
  // A hub that sends only free files cannot make a staged film's level: the page makes it from the
  // visitor's own map, with the server only the player carries (a larger program).
  const bool play = site.free() && player_built(site, spec);
  out.html += viewer_slot(site, spec, args, look, "", content_path(content.pack.sha), play);
  return out;
}

}  // namespace ge::hub
