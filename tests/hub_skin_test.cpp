// engine/hub/skin.hpp: a game's own look on the pages. A name is letters of the game's sheet with
// its text kept for a reader; a tinted sheet's ^digit is a colour, never shown; a page of one game
// is worn whole, a mixed one card by card; a hub without the content keeps the plain pages; the
// stylesheet and the pictures are served.
//
// ge:summary Test: the hub's per-game skins: letters, colour codes, worn pages, tabs, the routes
// ge:keywords test hub skin letters caret-colours tabs wear_page stylesheet plain-fallback
// ge:skill net testing
#include "hub/skin.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/map_tiles.hpp"
#include "hub/pages.hpp"
#include "hub/stills.hpp"
#include "temp_dir.hpp"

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

TEST(hub_skin_the_games_finer_letters_take_over_when_they_come) {
  int asked = 0;
  ge::hub::HubStills game;
  game.skin = [](std::string_view, std::string_view, GameSkin& s) {
    s.letters = flat(128, 128);
    s.pictures["bronze"] = flat(128, 128);
    s.pictures["plank"] = flat(24, 24);
    return true;
  };
  game.fine_skin = [&asked](std::string_view, std::string_view id, GameSkin& s, bool& more) {
    if (id != "q1" || ++asked < 2) return false;  // not made yet the first time
    more = asked < 4;  // the letters, the same again, then the pictures too
    // 'A' whole in a sheet twice as large, the rest see-through.
    s.letters = {256, 256, std::vector<uint8_t>(size_t(256) * 256 * 4)};
    for (int y = 64; y < 80; y++)
      for (int x = 16; x < 32; x++)
        for (int c = 0; c < 4; c++) s.letters.rgba[size_t(y * 256 + x) * 4 + size_t(c)] = 220;
    s.pictures["bronze"] = s.letters;
    if (!more) s.pictures["plank"] = flat(48, 48);
    return true;
  };
  ge::hub::StillsConfig config;
  config.thread = false;
  config.lacking_s = 0;
  ge::hub::Stills stills(game, config);
  const GameSkin* coarse = stills.skin("q1");
  CHECK(coarse != nullptr && !coarse->fine && stills.fine_awaited("q1"));
  CHECK(has(skin_css("q1", *coarse), "--px:pixelated"));
  stills.make_waiting();
  CHECK(asked == 1 && stills.skin("q1") == coarse);  // nothing finer, and it is asked again
  stills.make_waiting();
  const GameSkin* fine = stills.skin("q1");
  CHECK(asked == 2 && fine != coarse && fine->fine == 1 && stills.fine_awaited("q1"));
  CHECK(has(skin_css("q1", *fine), "--px:auto"));
  CHECK(has(skin_css("q1", *fine), "letters.png?fine1"));
  stills.make_waiting();
  CHECK(asked == 3 && stills.skin("q1") == fine);  // the same is not taken again
  stills.make_waiting();
  CHECK(asked == 4 && !stills.fine_awaited("q1") && stills.skin("q1") != fine);
  CHECK(fine->pictures.at("plank").width == 24);  // a page may still hold the one before
  fine = stills.skin("q1");
  CHECK(fine->fine == 2);
  stills.make_waiting();
  CHECK(asked == 4);  // all of it is there: never asked again
  // A cell of 16 in a rim of 4: 'A' (column 1, row 4) from 24 + 4 and 96 + 4.
  CHECK(fine->letters.width == 384 && fine->pitch == 1.5f);
  const auto alpha = [&](int x, int y) { return fine->letters.rgba[size_t(y * 384 + x) * 4 + 3]; };
  CHECK(alpha(28, 100) == 220 && alpha(24, 96) == 220);  // its edge carried on into the rim
  CHECK(alpha(23, 100) == 0 && alpha(48, 100) == 0);     // and nothing in the next cells
  CHECK(fine->pictures.at("bronze").width == 384);       // the second sheet the same way
  CHECK(fine->pictures.at("plank").width == 48);         // a picture as it is
  ge::hub::Answer a;
  CHECK(ge::hub::skin_answer(&stills, "/skin/q1/letters.png", a) && a.type == "image/png");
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

TEST(hub_skin_map_tiles_show_each_maps_picture_once_drawn_behind_a_live_matchs) {
  HubSpec hs = spec();
  std::vector<std::string> drawn;
  hs.stills.key = [](std::string_view, std::string_view, std::string_view map, int, int) {
    return std::string(map == "lacking" ? "" : "k");
  };
  hs.stills.render = [&](std::string_view, std::string_view, std::string_view map, int w, int h,
                         CardPicture& out, std::string&) {
    drawn.emplace_back(map);
    out = flat(w, h);
    return true;
  };
  StillsConfig c;
  c.thread = false;
  c.width = 32;
  c.height = 18;
  c.cache = (std::filesystem::temp_directory_path() / "hub_skin_test_tiles").string();
  ge::test::clear_dir(c.cache);
  Stills stills(hs.stills, c);
  const std::vector<MapTile> maps = {
      {"q1", "dm2", "/play/dm2"}, {"q1", "lacking", "/play/lacking"}, {"q1", "dm3", "/play/dm3"}};
  int waiting = 0;
  std::string h = map_tiles(&stills, maps, waiting);
  CHECK(waiting == 2 && !has(h, "<img") && has(h, "href=\"/play/dm3\""));
  CHECK(stills.ask("q1", "dm3") == StillState::waiting);  // a match on it now: it goes first
  CHECK(stills.make_waiting() == 2 && drawn == std::vector<std::string>({"dm3", "dm2"}));
  waiting = 0;
  h = map_tiles(&stills, maps, waiting);
  CHECK(waiting == 0 && has(h, "<img src=\"/still/q1/dm2.jpg\"") && !has(h, "/still/q1/lacking"));
  CHECK(has(h, "class=\"mapname\"><span class=\"gl\"") &&
        has(h, "<li class=\"skin s-q1\" data-map="));
  CHECK(stills.still("q1", "dm2") != nullptr && stills.still("q1", "dm2")->width == 32);
  ge::test::clear_dir(c.cache);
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

TEST(hub_skin_a_game_the_hub_leaves_out_has_its_content_never_asked) {
  HubSpec hs = spec();
  std::vector<std::string> asked;
  const auto skin = hs.stills.skin;
  const auto key = hs.stills.key;
  hs.stills.skin = [&](std::string_view at, std::string_view game, GameSkin& out) {
    asked.emplace_back(game);
    return skin(at, game, out);
  };
  hs.stills.look = [&](std::string_view, std::string_view game, CardLook&) {
    asked.emplace_back(game);
    return false;
  };
  hs.stills.key = [&](std::string_view at, std::string_view game, std::string_view map, int w,
                      int h) {
    asked.emplace_back(game);
    return key(at, game, map, w, h);
  };
  StillsConfig c;
  c.thread = false;
  c.left_out = {"q1", "q2"};
  const Stills stills(hs.stills, c);
  const Poller p;
  Answer a;
  a.type = "text/html";
  a.body = "<!doctype html>\n<html lang=\"en\"><head></head><body><header></header></body></html>";
  dress_page(a, p, hs, &stills, "/leaders");
  CHECK(has(a.body, "<html class=\"skin s-q3\""));  // the first game shown, not the first known
  Status s;
  s.mode = "ffa";
  s.map = "dm3";
  CHECK(skin_game(hs, &stills, s).empty());
  CHECK(!asked.empty());
  for (const std::string& g : asked) CHECK_MSG(g == "q3", g);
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
