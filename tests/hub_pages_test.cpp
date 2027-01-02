// engine/hub/pages.hpp: the hub's HTML pages. Text from a server is escaped, the routes answer the
// API, the pages, the stylesheet and a 404 page; the servers page puts the most interesting match
// first, filters by mode and lists the empty servers after; the players page puts people before
// bots; the overlay shows one server's scoreboard.
//
// ge:summary Test: the hub's pages (routing, escaping, card order, players, scoreboard, 404)
// ge:keywords test hub pages html escape route card order mode-filter players scoreboard css 404
// ge:skill net testing
#include "hub/pages.hpp"

#include <string>

#include "check.hpp"

using namespace ge::net;
using namespace ge::hub;

namespace {

HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  s.protocol = 42;
  s.modes = {{"4on4", 9}, {"ffa", 3}};
  s.score = "frags";
  return s;
}

HubNode node(uint32_t at, const std::string& name, const std::string& mode, int humans_on,
             int bots_on) {
  HubNode n;
  n.address = sim_address(at, 27500);
  n.kind = NodeKind::game;
  n.listed = n.have = true;
  n.changes = 1;
  n.status.name = name;
  n.status.mode = mode;
  n.status.map = "tower";
  n.status.phase = StatusPhase::playing;
  n.status.time_left_s = 125;
  n.status.max_players = 8;
  for (int i = 0; i < humans_on + bots_on; i++) {
    StatusPlayer p;
    p.name = (i < humans_on ? "human" : "botty") + std::to_string(i);
    p.score = i;
    p.flags = i < humans_on ? 0 : kPlayerBot;
    n.status.players.push_back(p);
  }
  return n;
}

Poller sample() {
  Poller p;
  p.nodes.push_back(node(10, "Bot Pit", "ffa", 0, 6));
  p.nodes.push_back(node(11, "Big <Four>", "4on4", 8, 0));
  p.nodes.push_back(node(12, "Quiet Duel", "ffa", 2, 0));
  p.nodes.push_back(node(13, "Empty Hall", "4on4", 0, 0));
  HubNode tv;
  tv.address = sim_address(20, 28000);
  tv.kind = NodeKind::tv;
  tv.listed = tv.have = true;
  p.nodes.push_back(tv);
  StatusStream st;
  st.node = tv.address;
  st.stream = 3;
  st.viewers = 5;
  p.nodes[1].status.streams.push_back(st);
  return p;
}

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}
size_t at(const std::string& s, const std::string& part) { return s.find(part); }

}  // namespace

TEST(escape_covers_markup_and_quotes) {
  CHECK(html_escape("a<b>&\"c'") == "a&lt;b&gt;&amp;&quot;c&#39;");
  CHECK(html_escape("plain") == "plain");
}

// A classic server's own bytes never reach a page as they are: each would be a broken character.
TEST(names_in_a_games_own_letters_are_readable) {
  CHECK(html_escape("\xc4\xe5\xe5\xf0<\x90\x93\x91>") == "Deep&lt;[1]&gt;");
  Poller p = sample();
  p.nodes[0].status.name = "\xd3\xe5\xf2\xf6\xe5\xf2 \x12\x13";
  p.nodes[0].status.players[0].name = "\x8d\xe2\xef\xf4";
  for (const std::string& h : {servers_page(p, spec(), "", 0), players_page(p, spec(), 0),
                               scoreboard_page(spec(), p.nodes[0])}) {
    CHECK(has(h, "Server 01") && !has(h, "\xf6\xe5") && !has(h, "\xef\xf4"));
  }
}

// An empty server is one to join as well, and a link that opens nothing says so.
TEST(an_empty_server_has_the_ways_in) {
  const std::string h = servers_page(sample(), spec(), "", 0);
  const std::string rest = h.substr(at(h, "Empty Hall"));
  CHECK(has(rest, "test-game://join/") && has(rest, "test-game://spectate/"));
  // The mark stands on what opens the game, and the page says so where it helps with a dead link.
  CHECK(has(rest, "class=\"btn opens\" href=\"test-game://join/"));
  CHECK(has(rest, "class=\"btn opens\" href=\"test-game://spectate/"));
  CHECK(has(h, "A button marked <i class=\"opens\"></i> does nothing?") && !has(h, "<script"));
}

TEST(routes_answer_pages_api_css_and_404) {
  const Poller p = sample();
  const HubSpec s = spec();
  Answer a = hub_answer(p, s, "/", 0);
  CHECK(a.code == 200 && a.type == "text/html" && a.max_age_s == kPageRefreshS);
  CHECK(has(a.body, "<!doctype html>") && has(a.body, "http-equiv=\"refresh\""));
  CHECK(hub_answer(p, s, "/v1/servers", 0).type == "application/json");
  CHECK(hub_answer(p, s, "/players", 0).code == 200);
  Answer css = hub_answer(p, s, "/style.css", 0);
  CHECK(css.code == 200 && css.type == "text/css" && css.max_age_s == 3600);
  CHECK(has(css.body, "prefers-color-scheme:dark") && has(css.body, "data-look=arena"));
  CHECK(!has(a.body, "data-look"));  // the engine's own look: no attribute
  HubSpec looked = s;
  looked.look = "alpine";
  CHECK(has(hub_answer(p, looked, "/", 0).body, "<html lang=\"en\" data-look=\"alpine\">"));
  Answer missing = hub_answer(p, s, "/nowhere<x>", 0);
  CHECK(missing.code == 404 && missing.type == "text/html");
  CHECK(has(missing.body, "/nowhere&lt;x&gt;") && !has(missing.body, "<x>"));
  CHECK(!has(missing.body, "http-equiv=\"refresh\""));
  CHECK(hub_answer(p, s, "/scoreboard/nonsense", 0).code == 404);
  CHECK(hub_answer(p, s, "/players/", 0).code == 200);  // a trailing slash is the same page
}

TEST(servers_page_orders_by_interest_and_escapes) {
  const Poller p = sample();
  const std::string h = servers_page(p, spec(), "", 0);
  CHECK(has(h, "Big &lt;Four&gt;") && !has(h, "Big <Four>"));
  CHECK(at(h, "Big &lt;Four&gt;") < at(h, "Quiet Duel"));              // full and human first
  CHECK(at(h, "Quiet Duel") < at(h, "Bot Pit"));                       // bots last among the live
  CHECK(has(h, "6 bots playing · ") && !has(h, "0 / 8 playing · 6"));  // bots alone
  CHECK(at(h, "Empty servers") < at(h, "Empty Hall"));                 // the empty ones after
  CHECK(at(h, "Bot Pit") < at(h, "Empty servers"));
  CHECK(has(h, "test-game://join/") && has(h, "test-game://spectate/"));
  // The whole card opens the Watch page: its name is the link, with no button for it.
  CHECK(has(h, "<a class=\"open\" href=\"/watch/sim:20:28000/3\"") && !has(h, ">Watch</a>"));
  CHECK(has(h, "2:05"));  // the time left
  CHECK(has(h, "<b>4</b> servers") && has(h, "<b>10</b> playing") && has(h, "<b>1</b> broadcast<"));
  // A map's banner hue is its name's, the same on every page; a match being played is live.
  CHECK(has(h, "class=\"map\" style=\"--h:") && has(h, "class=\"phase live\""));
  CHECK(!has(h, "teambar\"><i"));  // no server here reports teams: its place is kept, empty
  CHECK(!has(h, "/scoreboard/"));  // a streamer's page: no link to it among a player's
  // A score table with room for four, however few play.
  CHECK(has(h, "<tr><td>&nbsp;</td>"));
  CHECK(has(h, "<th>frags</th>"));
}

TEST(servers_page_filters_by_mode) {
  const Poller p = sample();
  const std::string h = servers_page(p, spec(), "ffa", 0);
  CHECK(has(h, "Quiet Duel") && has(h, "Bot Pit"));
  CHECK(!has(h, "Big &lt;Four&gt;") && !has(h, "Empty Hall"));
  CHECK(has(h, "href=\"/?mode=ffa\" class=\"on\""));
  const std::string routed = hub_answer(p, spec(), "/?mode=4on4", 0).body;
  CHECK(has(routed, "Big &lt;Four&gt;") && !has(routed, "Quiet Duel"));
}

TEST(players_page_puts_people_before_bots) {
  const Poller p = sample();
  const std::string h = players_page(p, spec(), 0);
  CHECK(at(h, "human0") < at(h, "botty0"));
  CHECK(has(h, "class=\"bot\">bot</td>"));
}

// The two pages say the same number for the same servers: a bot is nobody, a spectator is on and
// does not play.
TEST(the_players_page_counts_as_the_servers_page_does) {
  Poller p = sample();
  p.nodes[2].status.players[0].flags = kPlayerSpectator;
  const std::string who = players_page(p, spec(), 0);
  const std::string servers = servers_page(p, spec(), "", 0);
  CHECK(has(who, "<b>10</b> people on") && has(who, "<b>9</b> playing") &&
        has(who, "<b>6</b> bots"));
  CHECK(has(who, "<b>4</b> servers") && has(servers, "<b>9</b> playing"));
  p.nodes.resize(1);  // bots alone
  const std::string pit = players_page(p, spec(), 0);
  CHECK(has(pit, "<b>0</b> people on") && has(pit, "<b>0</b> playing") && has(pit, "botty0"));
  CHECK(has(servers_page(p, spec(), "", 0), "<b>0</b> playing"));
  p.nodes[0].status.players.clear();
  CHECK(!has(players_page(p, spec(), 0), " bots</span>"));
}

TEST(scoreboard_overlay_shows_one_server_ranked) {
  const Poller p = sample();
  const HubNode& n = p.nodes[2];
  const std::string addr = to_string(n.address);
  Answer a = hub_answer(p, spec(), "/scoreboard/" + addr, 0);
  CHECK(a.code == 200);
  CHECK(has(a.body, "Quiet Duel") && !has(a.body, "Bot Pit"));
  CHECK(at(a.body, "human1") < at(a.body, "human0"));  // the higher score first
  HubSpec low = spec();
  low.score_low_first = true;
  const std::string b = scoreboard_page(low, n);
  CHECK(at(b, "human0") < at(b, "human1"));
}

// A team's line is its name and its score: a ping belongs to a player.
TEST(a_teams_line_has_no_ping) {
  const Poller p = sample();
  HubNode n = p.nodes[2];
  n.status.teams = {{"red", 3, 0xaa0000}, {"blue", 9, 0x0000aa}};
  const std::string h = scoreboard_page(spec(), n);
  const size_t row = at(h, "<tr class=\"team\"");
  const std::string red = h.substr(row, h.find("</tr>", row) - row);
  size_t cells = 0;
  for (size_t i = red.find("<td"); i != std::string::npos; i = red.find("<td", i + 1)) ++cells;
  CHECK(has(red, "red") && has(red, ">3<") && cells == 3 && has(red, "<td></td>"));
  CHECK(has(h, "<th>ping</th>"));  // the players' own column stays
}

TEST(a_players_score_stands_on_the_teams_colour) {
  const Poller p = sample();
  HubNode n = p.nodes[2];
  n.status.teams = {{"red", 3, 0xaa0000}, {"blue", 9, 0x0000aa}};
  n.status.players.resize(3);
  for (auto& q : n.status.players) q.colour = 0;
  n.status.players[0].team = "red";
  n.status.players[1].team = "blue";
  n.status.players[1].colour = 0x00cc00;  // his own colour goes before the team's
  n.status.players[2].team.clear();
  const std::string h = scoreboard_page(spec(), n);
  CHECK(has(h, "<td class=\"own\" style=\"--t:#aa0000\">"));
  CHECK(has(h, "<td class=\"own\" style=\"--t:#00cc00\">"));
  CHECK(!has(h, "<td class=\"own\" style=\"--t:#0000aa\">"));
}

TEST(no_live_server_says_so) {
  Poller p;
  CHECK(has(servers_page(p, spec(), "", 0), "Nobody is playing right now."));
  CHECK(has(players_page(p, spec(), 0), "Nobody is on a server right now."));
}
