// THE PIECES EVERY HUB PAGE IS BUILT OF (pages.cpp's, shared with radar.cpp): the head with its
// title and stylesheet, the nav bar, the foot, a scoreboard, and an HTML answer.
//
// ge:summary The hub pages' shared pieces: head, nav, foot, the HTML answer
// ge:keywords hub pages head nav foot html answer save-glyph download
// ge:skill net
// ge:test tests/hub_pages_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "hub/api.hpp"
#include "hub/spec.hpp"
#include "net/status.hpp"

namespace ge::hub {

// The page's head (`refresh`: the meta refresh every kPageRefreshS) and the body's start.
std::string head(const HubSpec& spec, const std::string& title, bool refresh);
// ... refreshed every `every_s` seconds (0: never; a page that waits on a fetch).
std::string head(const HubSpec& spec, const std::string& title, bool refresh, int every_s);
// The nav bar, `on` the word of the page shown.
std::string nav(const HubSpec& spec, const char* on);
// The foot and the body's end; `game_links`: the page has links into the game (link.hpp), so it
// watches for one that opens nothing and says what is missing.
std::string foot(bool game_links = false);
// Whose a name in the scores is (its `data-p`): the raw name in hex, as the viewer says who it
// follows (`web::page_following`).
std::string player_mark(std::string_view raw_name);
// A record's scoreboard: the teams, then the players by score; the names in `skin`'s letters when
// the page or the card wears one (skin.hpp).
std::string scoreboard_html(const HubSpec& spec, const net::Status& s,
                            const GameSkin* skin = nullptr);
// `?game=<id>` for a link into the game (link.hpp) when the hub knows which game `s` is of, else
// "".
std::string link_query(const HubSpec& spec, const net::Status& s);
// A button that opens the installed game, `way` the link after its scheme ("join/10.0.0.5:27500"),
// already escaped for HTML; `word` one word ("Watch"), in `skin`'s letters when the page wears one,
// which the stylesheet puts the hub's mark before, so it is told from one that plays in the page.
// The tooltip and a screen reader say it whole ("Watch in <the game>"). `filled`: the page's main
// button.
std::string game_button(const HubSpec& spec, const std::string& way, std::string_view word,
                        const GameSkin* skin = nullptr, bool filled = false);
// A button that watches or plays in the page itself: `href` the page, already escaped, `word` its
// HTML, which the stylesheet puts a browser window before.
std::string page_button(const std::string& href, const std::string& word);
// The ways onto the server of `s` at `addr`, the same for a full one and an empty one: Join and
// Spectate open the game on this computer (link.hpp), Play here plays in the page when a forwarder
// reaches it (`page_forward`).
std::string ways_in(const HubSpec& spec, const net::Status& s, const std::string& addr,
                    bool page_forward, const GameSkin* skin = nullptr);
// The link that saves the recording at `href` as a glyph (a tray and an arrow into it); its word is
// the tooltip and what a screen reader says.
std::string save_glyph(const std::string& href);
// An HTML answer, cacheable for `max_age_s`; a page with a control gets its script (controls.hpp).
Answer html(int code, std::string body, int max_age_s);
// Whether a page can play a match on any map of the hub's (the bar's Play).
bool plays_maps(const HubSpec& spec);
// A game's name and a space, for a line about it ("No Quake II matches right now."); "" when
// `game` is none of a hub of several games.
std::string game_word(const HubSpec& spec, std::string_view game);
// A map's banner hue (0..359), the same for a name on every page and every hub.
int map_hue(std::string_view map);

}  // namespace ge::hub
