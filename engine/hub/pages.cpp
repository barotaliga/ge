// The hub's pages, defined: the routes and the HTML of each page (the stylesheet is style.cpp).
//
// ge:summary The hub's pages defined: routing, servers' cards, players, scoreboard
// ge:keywords hub pages html route card scoreboard players stylesheet escape
// ge:skill net
// ge:test tests/hub_pages_test.cpp
#include "hub/pages.hpp"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "hub/api.hpp"
#include "hub/board.hpp"
#include "hub/controls.hpp"
#include "hub/files_page.hpp"
#include "hub/games.hpp"
#include "hub/link.hpp"
#include "hub/page_parts.hpp"
#include "hub/pick_window.hpp"
#include "hub/picture_buttons.hpp"
#include "hub/radar.hpp"
#include "hub/relay_demos.hpp"
#include "hub/settings_page.hpp"
#include "hub/skin.hpp"
#include "hub/stills.hpp"
#include "hub/watch.hpp"

namespace ge::hub {

namespace gn = ge::net;

namespace {

const char* phase_word(gn::StatusPhase p) {
  switch (p) {
    case gn::StatusPhase::lobby:
      return "waiting";
    case gn::StatusPhase::countdown:
      return "starting";
    case gn::StatusPhase::playing:
      return "playing";
    case gn::StatusPhase::intermission:
      return "scores";
    case gn::StatusPhase::unknown:
      break;
  }
  return "";
}

// A LINK INTO THE GAME (Join, Spectate, Watch, Play; link.hpp) that opens nothing: a browser
// says nothing when no program on the computer knows the link's scheme, so the button looks dead.
// Every page with such links says what to do about it in its foot.
constexpr std::string_view kLinkHelp =
    "<p class=\"linkhelp\"><b>A button marked <i class=\"opens\"></i> does nothing?</b> It starts "
    "the "
    "game on this computer, which has to know these links first: install the game and run its "
    "command line once with <code>link register</code>.</p>";

std::string clock(int32_t seconds) {
  if (seconds < 0) return "";
  char out[16];
  std::snprintf(out, sizeof out, "%d:%02d", seconds / 60, seconds % 60);
  return out;
}

}  // namespace

std::string head(const HubSpec& spec, const std::string& title, bool refresh) {
  return head(spec, title, refresh, 0);
}

std::string head(const HubSpec& spec, const std::string& title, bool refresh, int every_s) {
  if (refresh) every_s = kPageRefreshS;
  std::string h =
      "<!doctype html>\n<html lang=\"en\"" +
      (spec.look.empty() ? std::string() : " data-look=\"" + html_escape(spec.look) + "\"") +
      "><head><meta charset=\"utf-8\">"
      "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">";
  if (every_s > 0) h += "<meta http-equiv=\"refresh\" content=\"" + std::to_string(every_s) + "\">";
  h += "<title>" + html_escape(title) + " · " + html_escape(spec.game) + "</title>";
  // No icon of its own: an empty one, so no browser asks for /favicon.ico and logs a 404.
  h += "<link rel=\"icon\" href=\"data:,\"><link rel=\"stylesheet\" "
       "href=\"/style.css\"></head>\n<body>";
  return h;
}

bool plays_maps(const HubSpec& spec) {
  return spec.map_files || std::any_of(spec.plays.begin(), spec.plays.end(),
                                       [](const HubGame& g) { return bool(g.map_files); });
}

std::string game_word(const HubSpec& spec, std::string_view game) {
  for (const HubGame& g : spec.plays)
    if (g.id == game) return html_escape(g.name) + " ";
  return "";
}

std::string nav(const HubSpec& spec, const char* on) {
  auto link = [&](const char* href, const char* word) {
    return std::string("<a href=\"") + href + "\"" +
           (std::string(word) == on ? " class=\"on\"" : "") + ">" + word + "</a>";
  };
  return "<header><a class=\"brand\" href=\"/\">" + html_escape(spec.game) + "</a><nav>" +
         link("/", "Servers") + link("/players", "Players") + link("/demos", "Demos") +
         (spec.movies ? link("/movies", "Movies") : std::string()) +
         (spec.stats
              ? link("/leaders", "Leaders") + link("/rivals", "Rivals") + link("/ladder", "Ladder")
              : std::string()) +
         (spec.results ? link("/results", "Results") : std::string()) +
         (plays_maps(spec) ? link("/play", "Play") : std::string()) +
         (has_settings(spec) ? link("/settings", "Settings") : std::string()) +
         (draws_files(spec) ? link("/files", "Your files") : std::string()) + link("/v1", "API") +
         "</nav></header>\n";
}

std::string foot(bool game_links) {
  return (game_links ? std::string(kLinkHelp) : std::string()) +
         "<footer>Read-only and public. The same data as JSON: <a href=\"/v1/servers\">/v1/servers"
         "</a>.</footer>\n</body></html>\n";
}

namespace {

struct Counts {
  int people = 0, bots = 0, spectators = 0, viewers = 0;
};

Counts counts(const gn::Status& s) {
  Counts c;
  for (const gn::StatusPlayer& p : s.players) {
    if (p.flags & gn::kPlayerViewer) {
      c.viewers++;
    } else if (p.flags & gn::kPlayerSpectator) {
      c.spectators++;
    } else {
      c.people++;
      c.bots += (p.flags & gn::kPlayerBot) ? 1 : 0;
    }
  }
  for (const gn::StatusStream& st : s.streams) c.viewers += st.viewers;
  return c;
}

std::vector<const gn::StatusPlayer*> ranked(const HubSpec& spec, const gn::Status& s) {
  std::vector<const gn::StatusPlayer*> v;
  for (const gn::StatusPlayer& p : s.players) {
    if ((p.flags & (gn::kPlayerSpectator | gn::kPlayerViewer)) == 0) v.push_back(&p);
  }
  std::stable_sort(v.begin(), v.end(), [&](const gn::StatusPlayer* a, const gn::StatusPlayer* b) {
    return spec.score_low_first ? a->score < b->score : a->score > b->score;
  });
  return v;
}

std::string colour_dot(uint32_t rgb) {
  char out[64];
  std::snprintf(out, sizeof out, "<i class=\"dot\" style=\"background:#%06x\"></i>",
                rgb & 0xffffffu);
  return out;
}

// A count in the sums: the number large, its word after ("1 server", "3 servers").
std::string sum_count(size_t n, const char* one, const char* many) {
  return "<span><b>" + std::to_string(n) + "</b>" + (n == 1 ? one : many) + "</span>";
}

// The scoreboard: the teams' lines, then the players' rows. A team's line is its name and its
// score, both in the plain letters, which read on any team's colour; a ping is a player's own.
// `least`: never fewer rows than this (empty ones after the players').
std::string scoreboard(const HubSpec& spec, const gn::Status& s, const GameSkin* skin,
                       size_t least = 0) {
  std::string h = "<table class=\"score\">";
  if (!s.teams.empty()) {
    for (const gn::StatusTeam& t : s.teams) {
      char colour[32];
      std::snprintf(colour, sizeof colour, " style=\"--t:#%06x\"", t.colour & 0xffffffu);
      h += "<tr class=\"team\"" + std::string(colour) + "><td>" + colour_dot(t.colour) +
           letters_html(skin, t.name) + "</td><td>" + letters_html(skin, std::to_string(t.score)) +
           "</td><td></td></tr>";
    }
  }
  h += "<tr class=\"cols\"><th>name</th><th>" + html_escape(spec.score) + "</th><th>ping</th></tr>";
  const std::vector<const gn::StatusPlayer*> rows = ranked(spec, s);
  for (const gn::StatusPlayer* p : rows) {
    std::string name = "<span class=\"who\">" + letters_html(skin, p->name) + "</span>";
    if (!p->team.empty()) name += " <small>" + html_escape(p->team) + "</small>";
    if (p->flags & gn::kPlayerBot) name += " <small class=\"bot\">bot</small>";
    // The score on the player's colour: his own, or his team's.
    uint32_t own = p->colour & 0xffffffu;
    for (const gn::StatusTeam& t : s.teams)
      if (own == 0 && !p->team.empty() && t.name == p->team) own = t.colour & 0xffffffu;
    char cell[48] = "<td>";
    if (own != 0) std::snprintf(cell, sizeof cell, "<td class=\"own\" style=\"--t:#%06x\">", own);
    h += "<tr data-p=\"" + player_mark(p->name) + "\"><td>" + name + "</td>" + cell +
         letters_html(skin, std::to_string(p->score)) + "</td><td>" +
         letters_html(skin, p->flags & gn::kPlayerBot ? "-" : std::to_string(p->ping_ms)) +
         "</td></tr>";
  }
  for (size_t i = rows.size(); i < least; i++) h += "<tr><td>&nbsp;</td><td></td><td></td></tr>";
  return h + "</table>";
}

// A card is as high as one with this many players, however few there are: only more make it higher.
constexpr int kLeastPlayers = 4;

// `page_forward`: a forwarder takes a browser page to this server (Play here opens /join/...).
// `stills`: the card's top is its picture (the map's still, the board in the game's charset) when
// the game has a board's look, the HTML board left out.
// `watch_any`: the hub answers /relay/<server> for any server (relays.hpp), so a match no engine TV
// carries opens that page.
std::string card(const HubSpec& spec, const HubNode& n, bool page_forward, const Stills* stills,
                 bool watch_any) {
  const gn::Status& s = n.status;
  const Counts c = counts(s);
  const std::string addr = gn::to_string(n.address);
  const std::string game = skin_game(spec, stills, s);
  const GameSkin* skin = stills ? stills->skin(game) : nullptr;
  // A game's own look is the page's: the map's picture with the board under it in the game's
  // letters. Without one the board is drawn into the picture (card.hpp).
  const bool pictured = skin == nullptr && stills != nullptr && stills->look(game) != nullptr;
  std::string h = "<article class=\"card phase-" + std::string(phase_word(s.phase)) +
                  (skin ? " " + skin_class(game) : std::string()) + "\">";
  if (pictured) {
    // Asked now, so it is drawn (or read from the disk) by the next refresh; the picture's address
    // names whether the still was there, so the page asks again once it is.
    const bool still = stills->ask(game, s.map) == StillState::ready;
    h += "<img class=\"shot\" src=\"/card/" + html_escape(addr) +
         ".jpg?v=" + std::to_string(n.changes) + (still ? "s" : "") +
         "\" width=\"960\" height=\"540\" alt=\"" + html_escape(s.mode) + " on " +
         html_escape(s.map) + "\">";
  } else {
    h += match_picture(
        spec, stills, s, game, skin,
        phase_word(s.phase) + (s.time_left_s >= 0 ? " " + clock(s.time_left_s) : std::string()),
        kLeastPlayers);
  }
  // The whole card opens the match (the link's reach is the card, style.cpp); the buttons lie over
  // it. A broadcast on the card is its Watch page; any other server's page starts one, or says why
  // it cannot be watched (relays.hpp).
  const std::string opens = !s.streams.empty()
                                ? watch_path(s.streams.front().node, s.streams.front().stream)
                            : watch_any ? "/relay/" + html_escape(addr)
                                        : std::string();
  const std::string name = letters_html(skin, s.name);
  h += "<h2 title=\"" + html_escape(said_name(skin, s.name)) + "\">" +
       (opens.empty()
            ? name
            : "<a class=\"open\" href=\"" + opens + "\" title=\"Watch\" aria-label=\"Watch " +
                  html_escape(s.name) + "\">" + name + "</a>") +
       (s.locked ? " <small>locked</small>" : "") + "</h2>";
  h += "<p class=\"meta\"><b>" + html_escape(s.mode.empty() ? "-" : s.mode) + "</b> · ";
  const std::string bots = std::to_string(c.bots) + (c.bots == 1 ? " bot" : " bots");
  if (c.bots > 0 && c.people == c.bots) {
    h += bots + " playing · " + std::to_string(s.max_players) + " places";
  } else {
    h += std::to_string(c.people - c.bots) + " / " + std::to_string(s.max_players) + " playing";
    if (c.bots) h += " · " + bots;
  }
  if (s.country[0]) h += " · " + html_escape(s.country);
  h += "</p>";
  // The teams' bar: each team's share of the scores, in its colour (two teams or more). Its place
  // and the watchers' line are kept on every card, so cards stay as high as each other.
  h += "<div class=\"teambar\">";
  if (s.teams.size() >= 2) {
    for (const gn::StatusTeam& t : s.teams) {
      char bar[96];
      std::snprintf(bar, sizeof bar, "<i style=\"flex:%d;background:#%06x\"></i>",
                    std::max(t.score, 0) + 1, t.colour & 0xffffffu);
      h += bar;
    }
  }
  h += "</div>";
  if (!pictured && !skin) h += scoreboard(spec, s, skin, kLeastPlayers);
  h += "<p class=\"watchers\">" + std::to_string(c.spectators) + " spectating · " +
       std::to_string(c.viewers) + " watching</p>";
  h += "<p class=\"act\">" + ways_in(spec, s, addr, page_forward, skin) + "</p>";
  h += "<p class=\"addr\"><code>" + html_escape(addr) + "</code></p></article>\n";
  return h;
}

// The games on now as tabs, `on` the one picked ("": all of them).
std::string game_tabs(const Stills* stills, const std::set<std::string>& games,
                      std::string_view on) {
  std::string h = "<div class=\"filters games\"><a href=\"/\"" +
                  std::string(on.empty() ? " class=\"on\"" : "") + ">All games</a>";
  for (const std::string& g : games) {
    const GameSkin* skin = stills ? stills->skin(g) : nullptr;
    h += "<a href=\"/?game=" + html_escape(g) + "\"" + (g == on ? " class=\"on\"" : "") + ">" +
         html_escape(skin && !skin->name.empty() ? skin->name : g) + "</a>";
  }
  return h + "</div>";
}

}  // namespace

// A map's banner hue (0..359), the same for a name on every page and every hub: FNV-1a of it.
int map_hue(std::string_view map) {
  uint32_t h = 2166136261u;
  for (const char ch : map) h = (h ^ static_cast<uint8_t>(ch)) * 16777619u;
  return static_cast<int>(h % 360u);
}

std::string player_mark(std::string_view raw_name) {
  std::string hex;
  for (const char c : raw_name) {
    char two[3];
    std::snprintf(two, sizeof two, "%02x", static_cast<unsigned char>(c));
    hex += two;
  }
  return hex;
}

std::string scoreboard_html(const HubSpec& spec, const gn::Status& s, const GameSkin* skin) {
  return scoreboard(spec, s, skin);
}

std::string link_query(const HubSpec& spec, const gn::Status& s) {
  // Only what the record says: a game guessed from its map could start the wrong one.
  const std::string game = skin_game(spec, nullptr, s);
  return link_game(game) ? "?game=" + game : "";
}

std::string game_button(const HubSpec& spec, const std::string& way, std::string_view word,
                        const GameSkin* skin, bool filled) {
  const std::string whole = std::string(word) + " in " + html_escape(spec.game);
  return std::string("<a class=\"btn opens") + (filled ? " watch" : "") + "\" href=\"" +
         link_scheme(spec.id) + "://" + way + "\" title=\"" + whole + "\" aria-label=\"" + whole +
         "\">" + letters_html(skin, word) + "</a>";
}

std::string page_button(const std::string& href, const std::string& word) {
  return "<a class=\"btn watch inpage\" href=\"" + href + "\" title=\"In this browser\">" + word +
         "</a>";
}

std::string ways_in(const HubSpec& spec, const gn::Status& s, const std::string& addr,
                    bool page_forward, const GameSkin* skin) {
  const std::string at = html_escape(addr), of = link_query(spec, s);
  std::string h = game_button(spec, "join/" + at + of, "Join", skin) +
                  game_button(spec, "spectate/" + at + of, "Spectate", skin);
  if (page_forward) h += page_button("/join/" + at, letters_html(skin, "Play here"));
  return h;
}

Answer html(int code, std::string body, int max_age_s) {
  if (const size_t end = body.find("</head>"); end != body.npos && has_controls(body))
    body.insert(end, controls_tag());
  Answer a;
  a.code = code;
  a.type = "text/html";
  a.body = std::move(body);
  a.max_age_s = max_age_s;
  return a;
}

// Every name a page writes comes through here, so this is where it becomes UTF-8 (`plain_text`): a
// classic server's bytes as they are would each show as a broken character.
std::string html_escape(std::string_view raw) {
  const std::string s = plain_text(raw);
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      case '"':
        out += "&quot;";
        break;
      case '\'':
        out += "&#39;";
        break;
      default:
        out += c;
    }
  }
  return out;
}

std::string servers_page(const Poller& p, const HubSpec& spec, std::string_view mode,
                         int64_t now_us, const Stills* stills, bool watch_any,
                         std::string_view game, bool has_player) {
  std::vector<std::pair<int64_t, const HubNode*>> live, empty;
  int people = 0, broadcasts = 0;
  std::set<std::string> games;  // the games on now: a tab each, and their looks on the page
  for (const HubNode& n : p.nodes) {
    if (!n.have) continue;
    if (n.kind == gn::NodeKind::tv && game.empty()) broadcasts++;
    if (n.kind != gn::NodeKind::game) continue;
    // Before the mode's filter: a filter that finds nothing changes neither the tabs nor the look.
    const std::string plays = skin_game(spec, stills, n.status);
    if (!plays.empty()) games.insert(plays);
    if (!mode.empty() && n.status.mode != mode) continue;
    if (!game.empty() && plays != game) continue;
    if (!game.empty()) broadcasts += static_cast<int>(n.status.streams.size());  // its own only
    const Counts c = counts(n.status);
    people += c.people - c.bots;
    (c.people > 0 || c.spectators > 0 ? live : empty).emplace_back(interest(spec, n, now_us), &n);
  }
  auto order = [](const auto& a, const auto& b) {
    if (a.first != b.first) return a.first > b.first;
    return gn::address_hash(a.second->address) < gn::address_hash(b.second->address);
  };
  std::sort(live.begin(), live.end(), order);
  std::sort(empty.begin(), empty.end(), order);

  std::string h = head(spec, "Servers", true) + nav(spec, "Servers") + "<main>";
  // A hub of several games has the switch under its bar instead (games.hpp).
  if (spec.plays.empty() && (games.size() > 1 || !game.empty()))
    h += game_tabs(stills, games, game);
  const std::string of_game = game.empty() ? "" : "game=" + html_escape(game);
  h += "<div class=\"filters\"><a href=\"/" + (of_game.empty() ? "" : "?" + of_game) + "\"" +
       std::string(mode.empty() ? " class=\"on\"" : "") + ">All</a>";
  for (const HubMode& m : spec.modes) {
    h += "<a href=\"/?mode=" + html_escape(m.name) + (of_game.empty() ? "" : "&amp;" + of_game) +
         "\"" + (m.name == mode ? " class=\"on\"" : "") + ">" + html_escape(m.name) + "</a>";
  }
  h += "</div>";
  h += "<p class=\"sum\">" + sum_count(live.size() + empty.size(), " server", " servers") +
       "<span class=\"live\"><b>" + std::to_string(people) + "</b> playing</span>" +
       sum_count(static_cast<size_t>(broadcasts), " broadcast", " broadcasts") + "</p>";
  h += stills ? "<section class=\"cards shots\">\n" : "<section class=\"cards\">\n";
  for (const auto& r : live)
    h += card(spec, *r.second, has_player && poller_page_forward(p, r.second->address) != nullptr,
              stills, watch_any);
  h += "</section>";
  if (live.empty()) {
    const std::string word = game_word(spec, game);
    h += "<p class=\"none\">" +
         (word.empty() ? "Nobody is playing right now." : "No " + word + "matches right now.") +
         "</p>";
  }
  h += channels_html(p);
  if (!empty.empty()) {
    h += "<h3>Empty servers</h3><ul class=\"empty\">";
    for (const auto& r : empty) {
      const gn::Status& s = r.second->status;
      const std::string addr = gn::to_string(r.second->address);
      h += "<li><b>" + html_escape(s.name) + "</b> " + html_escape(s.mode) + " · " +
           html_escape(s.map) + " · <code>" + html_escape(addr) + "</code><p class=\"act\">" +
           ways_in(spec, s, addr,
                   has_player && poller_page_forward(p, r.second->address) != nullptr) +
           "</p></li>";
    }
    h += "</ul>";
  }
  h += "</main>" + foot(true);
  // The page in one game's look, and each card of another in its own.
  const std::string look = page_game(spec, stills, game, games);
  if (stills)
    for (const std::string& g : games)
      if (g != look && stills->skin(g)) h.insert(h.find("</head>"), skin_link(g));
  if (!look.empty()) wear_page(h, look);
  return h;
}

std::string players_page(const Poller& p, const HubSpec& spec, int64_t now_us, const Stills* stills,
                         std::string_view target, bool watch_any, bool has_player) {
  struct Row {
    const gn::StatusPlayer* player;
    const HubNode* node;
  };
  const std::string only = picked_game(spec, target);  // "" on a hub of one game
  std::vector<Row> rows;
  size_t servers = 0, bots = 0;
  int playing = 0;
  for (const HubNode& n : p.nodes) {
    if (!n.have || n.kind != gn::NodeKind::game) continue;
    if (!only.empty() && skin_game(spec, stills, n.status) != only) continue;
    servers++;
    for (const gn::StatusPlayer& pl : n.status.players) {
      rows.push_back({&pl, &n});
      bots += (pl.flags & gn::kPlayerBot) ? 1 : 0;
    }
    const Counts c = counts(n.status);
    playing += c.people - c.bots;
  }
  std::stable_sort(rows.begin(), rows.end(), [&](const Row& a, const Row& b) {
    const bool ab = a.player->flags & gn::kPlayerBot, bb = b.player->flags & gn::kPlayerBot;
    if (ab != bb) return bb;  // people first
    const int64_t ia = interest(spec, *a.node, now_us), ib = interest(spec, *b.node, now_us);
    if (ia != ib) return ia > ib;
    return a.player->score > b.player->score;
  });
  std::string h = head(spec, "Players", true) + nav(spec, "Players") + "<main>";
  // Counted as the Servers page counts: a bot plays but is nobody. Who watches is on, not playing.
  h += "<p class=\"sum\">" + sum_count(rows.size() - bots, " person on", " people on") +
       "<span class=\"live\"><b>" + std::to_string(playing) + "</b> playing</span>" +
       (bots > 0 ? sum_count(bots, " bot", " bots") : std::string()) +
       sum_count(servers, " server", " servers") + "</p>";
  h += "<table class=\"players\"><tr><th>name</th><th>doing</th><th>server</th><th>mode</th><th>" +
       html_escape(spec.score) + "</th></tr>";
  std::set<std::string> worn;  // each row in its own game's look
  // A press on a row opens its server's card over this page (`?card=<address>`): a link, so it
  // needs no script and the page's refresh keeps it open.
  const std::string game_picked = query_param(target, "game");
  const std::string here = "/players", of_game = game_picked.empty()
                                                     ? std::string()
                                                     : "game=" + html_escape(game_picked);
  for (const Row& r : rows) {
    const std::string game = skin_game(spec, stills, r.node->status);
    const GameSkin* skin = stills ? stills->skin(game) : nullptr;
    if (skin) worn.insert(game);
    const uint8_t f = r.player->flags;
    const char* doing = (f & gn::kPlayerBot)         ? "bot"
                        : (f & gn::kPlayerViewer)    ? "watching"
                        : (f & gn::kPlayerSpectator) ? "spectating"
                                                     : "playing";
    h += (skin ? "<tr class=\"" + skin_class(game) + "\"><td>" : std::string("<tr><td>")) +
         "<a class=\"open\" href=\"" + here + "?" + (of_game.empty() ? "" : of_game + "&amp;") +
         "card=" + html_escape(gn::to_string(r.node->address)) + "\">" +
         letters_html(skin, r.player->name) + "</a></td><td class=\"" + doing + "\">" + doing +
         "</td><td>" + letters_html(skin, r.node->status.name) + "</td><td>" +
         html_escape(r.node->status.mode) + "</td><td>" + std::to_string(r.player->score) +
         "</td></tr>";
  }
  h += "</table>";
  if (rows.empty())
    h += "<p class=\"none\">Nobody is on a " + game_word(spec, only) + "server right now.</p>";
  gn::Address at;
  const HubNode* shown =
      gn::parse_address(query_param(target, "card"), at) ? poller_find(p, at) : nullptr;
  if (shown && shown->have && shown->kind == gn::NodeKind::game) {
    const std::string shut = here + (of_game.empty() ? "" : "?" + of_game);
    h +=
        "<div class=\"over\"><a class=\"shut\" href=\"" + shut + "\" aria-label=\"Close\"></a>" +
        card(spec, *shown, has_player && poller_page_forward(p, at) != nullptr, stills, watch_any) +
        "</div>";
    if (std::string g = skin_game(spec, stills, shown->status); stills && stills->skin(g))
      worn.insert(std::move(g));
  }
  const std::string look = page_game(spec, stills, game_picked, worn);
  for (const std::string& g : worn)
    if (g != look) h.insert(h.find("</head>"), skin_link(g));
  h += "</main>" + foot(shown != nullptr);
  if (!look.empty()) wear_page(h, look);
  return h;
}

std::string scoreboard_page(const HubSpec& spec, const HubNode& n, const Stills* stills) {
  const gn::Status& s = n.status;
  const std::string game = skin_game(spec, stills, s);
  const GameSkin* skin = stills ? stills->skin(game) : nullptr;
  std::string h = head(spec, said_name(skin, s.name), true);
  if (skin) h.insert(h.find("</head>"), skin_link(game));
  h += "<main class=\"overlay" + (skin ? " " + skin_class(game) : std::string()) + "\">";
  h += "<h2>" + letters_html(skin, s.name) + "</h2><p class=\"meta\">" + html_escape(s.mode) +
       " · " + html_escape(s.map) + " · " + phase_word(s.phase) +
       (s.time_left_s >= 0 ? " " + clock(s.time_left_s) : std::string()) + "</p>";
  h += scoreboard(spec, s, skin);
  return h + "</main></body></html>\n";
}

std::string utc_text(int64_t unix_s) {
  // Days to a civil date (the proleptic Gregorian calendar), integers only.
  const int64_t days = unix_s >= 0 ? unix_s / 86400 : (unix_s - 86399) / 86400;
  const int64_t secs = unix_s - days * 86400;
  const int64_t z = days + 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const int64_t doe = z - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  const int64_t d = doy - (153 * mp + 2) / 5 + 1;
  const int64_t m = mp < 10 ? mp + 3 : mp - 9;
  const int64_t y = yoe + era * 400 + (m <= 2 ? 1 : 0);
  char out[96];
  std::snprintf(out, sizeof out, "%04lld-%02lld-%02lld %02lld:%02lld", static_cast<long long>(y),
                static_cast<long long>(m), static_cast<long long>(d),
                static_cast<long long>(secs / 3600), static_cast<long long>(secs / 60 % 60));
  return out;
}

std::string save_glyph(const std::string& href) {
  return "<a class=\"btn save\" href=\"" + href +
         "\" title=\"Save the recording\" aria-label=\"Save the recording\" download>"
         "<svg viewBox=\"0 0 24 24\" aria-hidden=\"true\"><path d=\"M12 3v12M7 10l5 5 5-5M4 16v4h16"
         "v-4\"/></svg></a>";
}

std::string demos_page(const Site& site, const HubSpec& spec, std::string_view target) {
  const Archive* a = site.archive;
  const int64_t unix_s = site.unix_s;
  std::string h = head(spec, "Demos", false) + nav(spec, "Demos") + "<main>";
  if (!a) {
    return h + "<p class=\"none\">This hub keeps no demos.</p></main>" + foot();
  }
  DemoQuery q = demo_query(target);
  const std::string picked = picked_game(spec, target);
  if (!picked.empty()) q.plays = picked;
  const DemoPage page = archive_search(*a, q, unix_s);
  h += "<form class=\"search\" action=\"/demos\" method=\"get\">";
  if (!picked.empty())
    h += "<input type=\"hidden\" name=\"game\" value=\"" + html_escape(picked) + "\">";
  h += "<input name=\"player\" placeholder=\"player\" value=\"" + html_escape(q.player) + "\">";
  h += "<input name=\"map\" placeholder=\"" + html_escape(spec.map_word) + "\" value=\"" +
       html_escape(q.map) + "\">";
  h += "<select name=\"mode\"><option value=\"\">any mode</option>";
  for (const HubMode& m : spec.modes) {
    h += "<option" + std::string(m.name == q.mode ? " selected" : "") + ">" + html_escape(m.name) +
         "</option>";
  }
  h += "</select><input name=\"tag\" placeholder=\"tag\" value=\"" + html_escape(q.tag) +
       "\"><button>Search</button></form>";
  h += "<p class=\"sum\">" + sum_count(static_cast<size_t>(page.total), " demo", " demos");
  if (page.pages > 1) {
    h +=
        "<span>page " + std::to_string(page.page) + " of " + std::to_string(page.pages) + "</span>";
  }
  h += "</p>";
  const bool viewer = viewer_built(site, spec);
  h += "<table class=\"demos\"><tr><th>when</th><th>mode</th><th>" + html_escape(spec.map_word) +
       "</th><th>players</th><th>length</th><th></th></tr>";
  std::set<std::string> worn;  // each row in its own game's look
  for (const DemoRow* r : page.rows) {
    const std::string game = spec.demo_game ? spec.demo_game(*r) : std::string();
    const GameSkin* skin = site.stills ? site.stills->skin(game) : nullptr;
    if (skin) worn.insert(game);
    std::string who;
    if (!r->teams.empty()) {
      for (size_t i = 0; i < r->teams.size(); i++) {
        who += (i ? " vs " : "") + letters_html(skin, r->teams[i].name);
      }
      who += ": ";
    }
    for (size_t i = 0; i < r->players.size(); i++) {
      who += (i ? ", " : "") + letters_html(skin, r->players[i].name);
    }
    std::string scores;
    for (const DemoTeam& t : r->teams) {
      if (t.scored) scores += html_escape(t.name) + " " + std::to_string(t.score) + " · ";
    }
    for (const DemoPlayer& p : r->players) {
      if (p.scored) scores += html_escape(p.name) + " " + score_text(spec, p.score) + " · ";
    }
    if (scores.size() >= 4) scores.resize(scores.size() - 4);  // the last " · "
    const std::string length = r->duration_ms >= 0
                                   ? clock(static_cast<int32_t>(r->duration_ms / 1000))
                                   : std::string("cut short");
    h += (skin ? "<tr class=\"" + skin_class(game) + "\"><td>" : std::string("<tr><td>")) +
         utc_text(r->start_s) + "<br><small>" + html_escape(r->server) + "</small></td><td>" +
         html_escape(r->mode) + "</td><td>" + letters_html(skin, r->map, true) + "</td><td>" + who;
    if (!scores.empty()) {
      h += "<details><summary>scores</summary>" + scores + "</details>";
    }
    for (const std::string& t : r->tags) h += " <span class=\"tag\">" + html_escape(t) + "</span>";
    h += "</td><td>";
    h += length;
    h += "</td><td><div class=\"act\">";
    // The page's own viewer, when served, is the way in, the game beside it. With none the demo's
    // page has only its scores and pictures to show. A run has no game link: Watch is its one way
    // in.
    std::string in_game;
    if (!r->run) {
      in_game = game_button(
          spec, "demo/" + r->sha + (link_host(site.host) ? "?hub=" + site.host : std::string()),
          "Watch");
    }
    const bool in_page = r->run || viewer;
    if (in_page) {
      h += page_button("/demo/" + r->sha, "Watch") + in_game;
    } else {
      h += in_game + "<a class=\"btn\" href=\"/demo/" + r->sha + "\">Details</a>";
    }
    h += save_glyph("/" + row_path(*r));
    if (r->radar) h += "<a class=\"btn\" href=\"/radar/" + r->sha + "\">Map</a>";
    h += "</div></td></tr>";
  }
  h += "</table>";
  if (page.rows.empty())
    h += "<p class=\"none\">No " + game_word(spec, picked) + "demo matches.</p>";
  if (site.relay_demos != nullptr && page.page == 1)
    h += relay_demos_html(*site.relay_demos, spec, q);
  if (page.pages > 1) {
    auto with_page = [&](int n) {
      std::string link = "/demos?page=" + std::to_string(n);
      const std::pair<const char*, const std::string*> keep[] = {{"player", &q.player},
                                                                 {"map", &q.map},
                                                                 {"mode", &q.mode},
                                                                 {"tag", &q.tag},
                                                                 {"game", &picked}};
      for (const auto& [k, v] : keep) {
        if (!v->empty()) link += std::string("&amp;") + k + "=" + html_escape(*v);
      }
      return link;
    };
    h += "<p class=\"pager\">";
    if (page.page > 1) h += "<a href=\"" + with_page(page.page - 1) + "\">newer</a>";
    if (page.page < page.pages) h += "<a href=\"" + with_page(page.page + 1) + "\">older</a>";
    h += "</p>";
  }
  h += "</main>" + foot(true);
  const std::string look = page_game(spec, site.stills, query_param(target, "game"), worn);
  for (const std::string& g : worn)
    if (g != look) h.insert(h.find("</head>"), skin_link(g));
  if (!look.empty()) wear_page(h, look);
  return h;
}

namespace {

Answer one_answer(const Poller& p, const HubSpec& spec, std::string_view target, int64_t now_us,
                  const Site& site) {
  if (Answer a; archive_answer(site.archive, target, site.unix_s, a)) {
    std::string path = target_path(target);
    while (path.size() > 1 && path.back() == '/') path.pop_back();
    if (site.relay_demos != nullptr && path == "/v1/demos") {
      relay_demos_api(*site.relay_demos, target, a);
      a.max_age_s = std::min(a.max_age_s, 30);
    }
    return a;
  }
  if (Answer a; radar_answer(site.archive, spec, target, a)) return a;
  if (Answer a; watch_answer(p, spec, target, now_us, site, a)) return a;
  if (Answer a; settings_answer(spec, target, a, site)) return a;
  if (Answer a; files_answer(spec, site, target, a)) return a;
  std::string path = target_path(target);
  if (path == "/v1" || path.rfind("/v1/", 0) == 0)
    return api_answer(p, spec, target, now_us, site.relays);
  while (path.size() > 1 && path.back() == '/') path.pop_back();
  if (path == "/demos") return html(200, demos_page(site, spec, target), 30);
  if (path == "/" || path.empty()) {
    return html(200,
                servers_page(p, spec, query_param(target, "mode"), now_us, site.stills, site.relays,
                             query_param(target, "game"), player_built(site, spec)),
                kPageRefreshS);
  }
  if (Answer a; stills_answer(p, spec, site.stills, path, a)) return a;
  if (Answer a; skin_answer(site.stills, path, a)) return a;
  if (Answer a; pick_answer(site.picks, path, a)) return a;
  if (path == "/players")
    return html(
        200,
        players_page(p, spec, now_us, site.stills, target, site.relays, player_built(site, spec)),
        kPageRefreshS);
  if (path == "/style.css") {
    Answer a = html(200, hub_stylesheet(), 3600);
    a.type = "text/css";
    return a;
  }
  if (path == "/controls.js") {
    Answer a = html(200, std::string(controls_script()), 3600);
    a.type = "text/javascript";
    return a;
  }
  const std::string kBoard = "/scoreboard/";
  if (path.rfind(kBoard, 0) == 0) {
    gn::Address a;
    const HubNode* n =
        gn::parse_address(path.substr(kBoard.size()), a) ? poller_find(p, a) : nullptr;
    if (n && n->have) return html(200, scoreboard_page(spec, *n, site.stills), kPageRefreshS);
  }
  return html(404,
              head(spec, "Not found", false) + nav(spec, "") +
                  "<main><h2>Not found</h2><p>Nothing is at " + html_escape(path) +
                  ". The servers are on <a href=\"/\">the front page</a>.</p></main>" + foot(),
              0);
}

}  // namespace

Answer hub_answer(const Poller& p, const HubSpec& spec, std::string_view target, int64_t now_us,
                  const Site& site) {
  Answer a = one_answer(p, spec, target, now_us, site);
  if (site.games != nullptr) switch_on(a, *site.games, p, spec, target, site.stills);
  return a;
}

}  // namespace ge::hub
