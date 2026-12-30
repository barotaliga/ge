// engine/hub/skin.hpp: a game's own look on the pages. A name is letters of the game's sheet with
// its text kept for a reader; a tinted sheet's ^digit is a colour, never shown; a page of one game
// is worn whole, a mixed one card by card; a hub without the content keeps the plain pages; the
// stylesheet and the pictures are served.
//
// ge:summary Test: the hub's per-game skins: letters, colour codes, worn pages, tabs, the routes
// ge:keywords test hub skin letters caret-colours tabs wear_page stylesheet plain-fallback
// ge:skill net testing
#include "hub/skin.hpp"

#include <string>

#include "check.hpp"
#include "hub/pages.hpp"
#include "hub/stills.hpp"

using namespace ge::net;
using namespace ge::hub;

namespace {

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

CardPicture flat(int w, int h) {
  CardPicture p;
  p.width = w;
  p.height = h;
  p.rgba.assign(size_t(w) * size_t(h) * 4, 200);
  return p;
}

// Two games with a look ("q1", and "q3" whose letters are a shape), one without ("q2"); q1's
// content holds dm3 and no other map.
HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  s.games = {"q1", "q2", "q3"};
  s.stills.game_of = [](const Status& st) { return st.mode == "ffa" ? "" : st.mode; };
  s.stills.key = [](std::string_view, std::string_view game, std::string_view map, int, int) {
    return std::string(game == "q1" && map == "dm3" ? "k" : "");
  };
  s.stills.skin = [](std::string_view, std::string_view game, GameSkin& out) {
    if (game == "q2") return false;
    out.name = game == "q1" ? "Quake" : "Quake III";
    out.letters = flat(128, 128);
    out.banner = flat(32, 20);
    out.tint = game == "q3";
    out.accent = 0x123456;
    out.pictures["rank_1"] = flat(16, 16);
    return true;
  };
  return s;
}

HubNode server(int port, const std::string& game, const std::string& map, const std::string& who) {
  HubNode n;
  n.kind = NodeKind::game;
  n.have = true;
  CHECK(parse_address("127.0.0.1:" + std::to_string(port), n.address));
  n.status.name = "Server " + std::to_string(port);
  n.status.mode = game;
  n.status.map = map;
  StatusPlayer p;
  p.name = who;
  n.status.players.push_back(p);
  return n;
}

}  // namespace

TEST(hub_skin_letters_are_the_sheets_cells_with_the_text_kept) {
  GameSkin s;
  s.letters = flat(128, 128);
  // 0xe1: the second set's "a". The name is said in plain letters.
  const std::string h = letters_html(&s, "<\xe1 b");
  CHECK(has(h, "aria-label=\"&lt;a b\""));
  CHECK(has(h, "class=\"g3c\">&lt;</i>"));
  CHECK(has(h, "class=\"ge1\">a</i>"));
  CHECK(has(letters_html(&s, "7", true), "class=\"gb7\">"));
  CHECK(letters_html(nullptr, "<\xe1") == "&lt;a");
}

TEST(hub_skin_a_shapes_colour_codes_colour_and_are_not_shown) {
  GameSkin s;
  s.letters = flat(256, 256);
  CHECK(has(letters_html(&s, "^1a"), "g5e"));  // a painted sheet has no codes
  s.tint = true;
  const std::string h = letters_html(&s, "^1a^7b");
  CHECK(has(h, "class=\"g61 c1\">a</i>") && has(h, "class=\"g62 c7\">b</i>"));
  CHECK(has(h, "aria-label=\"ab\"") && !has(h, "g5e"));
  CHECK(said_name(&s, "^1a^7b") == "ab" && said_name(nullptr, "^1a") == "^1a");
}

TEST(hub_skin_one_games_page_is_worn_whole_and_a_mixed_one_card_by_card) {
  const HubSpec hs = spec();
  StillsConfig c;
  c.thread = false;
  const Stills stills(hs.stills, c);
  Poller p;
  p.nodes = {server(1, "q1", "dm6", "ann")};
  std::string h = servers_page(p, hs, "", 0, &stills);
  CHECK(has(h, "<html class=\"skin s-q1\"") && has(h, "/skin/q1.css") && has(h, "banner"));
  CHECK(!has(h, "All games"));
  // The scores are over the picture, not in a list under it.
  CHECK(has(h, "class=\"map scored\"") && has(h, "aria-label=\"ann\"") && !has(h, "<table"));
  p.nodes.push_back(server(2, "q3", "q3dm6", "^2bob"));
  p.nodes.push_back(server(3, "q2", "q2dm1", "cat"));
  h = servers_page(p, hs, "", 0, &stills);
  // One look for the page (the hub's first game shown that has one), each card in its own.
  CHECK(has(h, "<html class=\"skin s-q1\"") && has(h, "phase- skin s-q1\"") &&
        has(h, "phase- skin s-q3\""));
  CHECK(has(h, "/skin/q1.css") && has(h, "/skin/q3.css") && !has(h, "/skin/q2.css"));
  CHECK(has(h, "<a href=\"/?game=q3\">Quake III</a>") && has(h, "cat"));
  // The players' rows and a server's overlay wear their game's look too.
  const std::string who = players_page(p, hs, 0, &stills);
  CHECK(has(who, "<tr class=\"skin s-q3\">") && has(who, "/skin/q3.css") && !has(who, "^2bob"));
  CHECK(has(who, "<tr><td><a class=\"open\"") && has(who, ">cat</a>"));
  CHECK(has(who, "<html class=\"skin s-q1\""));
  const std::string board = scoreboard_page(hs, p.nodes[1], &stills);
  CHECK(has(board, "overlay skin s-q3") && has(board, "/skin/q3.css") && !has(board, "^2bob"));
  // A mode nothing plays keeps the look and the games' tabs.
  h = servers_page(p, hs, "RACE", 0, &stills);
  CHECK(has(h, "<html class=\"skin s-q1\"") && has(h, "?game=q3") && !has(h, "<article"));
  h = servers_page(p, hs, "", 0, &stills, false, "q3");
  CHECK(has(h, "<html class=\"skin s-q3\""));
  CHECK(has(h, "aria-label=\"Server 2\"") && !has(h, "aria-label=\"Server 1\""));
}

TEST(hub_skin_a_player_pressed_opens_his_servers_card_over_the_page) {
  const HubSpec hs = spec();
  StillsConfig c;
  c.thread = false;
  const Stills stills(hs.stills, c);
  Poller p;
  p.nodes = {server(1, "q1", "dm6", "ann"), server(2, "q3", "q3dm6", "bob")};
  std::string h = players_page(p, hs, 0, &stills);
  CHECK(has(h, "href=\"/players?card=127.0.0.1:2\"") && !has(h, "class=\"over\""));
  h = players_page(p, hs, 0, &stills, "/players?game=q1&card=127.0.0.1:2");
  CHECK(has(h, "class=\"over\"><a class=\"shut\" href=\"/players?game=q1\""));
  CHECK(has(h, "<article class=\"card phase- skin s-q3\"") && has(h, "class=\"map scored\""));
  CHECK(!has(players_page(p, hs, 0, &stills, "/players?card=127.0.0.1:9"), "class=\"over\""));
}

TEST(hub_skin_a_page_that_knows_no_game_wears_the_hubs_first_look) {
  const HubSpec hs = spec();
  StillsConfig c;
  c.thread = false;
  const Stills stills(hs.stills, c);
  const Poller p;
  Answer a;
  a.type = "text/html";
  a.body = "<!doctype html>\n<html lang=\"en\"><head></head><body><header></header></body></html>";
  const std::string plain = a.body;
  dress_page(a, p, hs, &stills, "/leaders");
  CHECK(has(a.body, "<html class=\"skin s-q1\""));
  const std::string worn = a.body;
  dress_page(a, p, hs, &stills, "/leaders?game=q3");
  CHECK_MSG(a.body == worn, "a page that wears a look keeps it");
  a.body = plain;
  dress_page(a, p, hs, &stills, "/leaders?game=q3");
  CHECK(has(a.body, "<html class=\"skin s-q3\""));
}

TEST(hub_skin_a_server_that_names_no_game_is_the_one_whose_content_holds_its_map) {
  const HubSpec hs = spec();
  StillsConfig c;
  c.thread = false;
  const Stills stills(hs.stills, c);
  Status s;
  s.mode = "ffa";
  s.map = "dm3";
  CHECK(skin_game(hs, &stills, s) == "q1");
  s.map = "elsewhere";
  CHECK(skin_game(hs, &stills, s).empty());
  CHECK(skin_game(hs, nullptr, s).empty());
}

TEST(hub_skin_without_the_content_the_pages_are_plain) {
  Poller p;
  p.nodes = {server(1, "q1", "dm6", "ann")};
  const std::string h = servers_page(p, spec(), "", 0);
  CHECK(!has(h, "skin") && !has(h, "class=\"gl\"") && has(h, "ann"));
}

TEST(hub_skin_the_stylesheet_and_the_pictures_are_served) {
  const HubSpec hs = spec();
  StillsConfig c;
  c.thread = false;
  const Stills stills(hs.stills, c);
  Answer a;
  CHECK(skin_answer(&stills, "/skin/q1.css", a) && a.type == "text/css");
  CHECK(has(a.body, "--accent:#123456") &&
        has(a.body, "background-image:var(--sheet,url(/skin/q1/letters.png))"));
  CHECK(skin_answer(&stills, "/skin/q3.css", a) && has(a.body, "mask-image"));
  CHECK(skin_answer(&stills, "/skin/q1/letters.png", a) && a.type == "image/png");
  CHECK(skin_answer(&stills, "/skin/q1/p/rank_1.png", a) && a.type == "image/png");
  CHECK(skin_answer(&stills, "/skin/q1/banner.jpg", a) && a.type == "image/jpeg");
  for (const char* none :
       {"/skin/q1/p/none.png", "/skin/q1/p/.png", "/skin/q1/p/rank_1", "/skin/q1/tile.jpg",
        "/skin/q2.css", "/skin/../q1.css", "/skin/q1", "/x"})
    CHECK(!skin_answer(&stills, none, a));
}
