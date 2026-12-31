// engine/hub/board.hpp: the scores over the map's picture. A game's own layout is placed as it
// says, with its pictures and its own sheet of letters; what cannot be drawn is left out; a game
// that gives none has the plain board: the teams first, the players by score, the watchers at the
// foot; a map nobody plays has no board; a hub without the game's data keeps the list.
//
// ge:summary Test: the hub's scoreboards over the map's picture: a game's layout and the plain one
// ge:keywords test hub scoreboard board_html plain_board team-totals watchers picture-route
// ge:skill net testing
#include "hub/board.hpp"

#include <limits>
#include <string>
#include <utility>

#include "check.hpp"
#include "hub/pages.hpp"
#include "hub/skin.hpp"

using namespace ge::net;
using namespace ge::hub;

namespace {

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

StatusPlayer player(const char* name, int score, int ping, const char* team, uint8_t flags = 0) {
  StatusPlayer p;
  p.name = name;
  p.score = score;
  p.ping_ms = static_cast<uint16_t>(ping);
  p.team = team;
  p.flags = flags;
  return p;
}

Status match() {
  Status s;
  s.players = {player("low", 3, 25, "red"), player("high", 9, 13, "blue"),
               player("cam", 0, 40, "", kPlayerSpectator)};
  s.teams = {{"red", 3, 0xaa0000}, {"blue", 9, 0x0000aa}};
  return s;
}

const BoardItem* item(const BoardSheet& b, const std::string& text) {
  for (const BoardItem& i : b.items) {
    if (i.text == text) return &i;
  }
  return nullptr;
}

GameSkin skin() {
  GameSkin s;
  CardPicture p;
  p.width = p.height = 16;
  p.rgba.assign(size_t{16} * 16 * 4, 200);
  s.letters = p;
  s.pictures["rank"] = p;
  s.pictures["thin"] = p;
  return s;
}

}  // namespace

TEST(hub_board_the_plain_one_has_teams_first_players_by_score_watchers_at_the_foot) {
  const BoardSheet b = plain_board(HubSpec{}, match());
  const BoardItem *blue = item(b, "blue"), *red = item(b, "red"), *high = item(b, "high"),
                  *low = item(b, "low"), *foot = item(b, "watching: cam");
  CHECK(blue && red && high && low && foot);
  if (!(blue && red && high && low && foot)) return;
  CHECK(blue->y < red->y && red->y < high->y && high->y < low->y && low->y < foot->y);
  CHECK(high->x == low->x && foot->alt);
  bool box = false;  // the player's box in his team's colour when he has none of his own
  for (const BoardItem& i : b.items)
    box |= i.kind == BoardItem::Kind::fill && i.rgb == 0x0000aa && i.y > red->y;
  CHECK(box);
  for (const BoardItem& i : b.items) {
    const float cells = i.kind == BoardItem::Kind::letters ? static_cast<float>(i.text.size()) : 1;
    CHECK(i.x >= 0 && i.x + i.w * cells <= static_cast<float>(b.width));
    CHECK(i.y >= 0 && i.y + i.h <= static_cast<float>(b.height));
  }
}

TEST(hub_board_a_full_server_makes_a_taller_sheet_and_a_crowd_of_watchers_fits_its_line) {
  Status s;
  for (int i = 0; i < 16; i++) s.players.push_back(player("someone with a long name", i, 9, ""));
  const int few = plain_board(HubSpec{}, match()).height;
  for (int i = 0; i < 30; i++) s.players.push_back(player("watcher", 0, 9, "", kPlayerSpectator));
  const BoardSheet b = plain_board(HubSpec{}, s);
  CHECK(b.height > few);
  const BoardItem& foot = b.items.back();
  CHECK(has(foot.text, " +") && foot.x >= 0);
  CHECK(foot.x + 8 * static_cast<float>(foot.text.size()) <= static_cast<float>(b.width));
}

TEST(hub_board_a_games_own_is_placed_as_it_says_and_what_cannot_be_drawn_is_left_out) {
  HubSpec spec;
  spec.stills.board = [](std::string_view game, const Status&, BoardSheet& out) {
    if (game != "q1") return false;
    out.width = 320;
    out.height = 64;
    BoardItem i;
    i.kind = BoardItem::Kind::picture;
    i.x = 88;
    i.text = "rank";
    out.items.push_back(i);
    i.text = "lacking";
    out.items.push_back(i);
    i.text = "../x";
    out.items.push_back(i);
    i.kind = BoardItem::Kind::letters;
    i.text = "<frag>";
    i.sheet = "thin";
    i.h = 16;
    i.shadow = true;
    out.items.push_back(i);
    i.text = "nowhere";
    i.x = std::numeric_limits<float>::quiet_NaN();
    out.items.push_back(i);
    return true;
  };
  const std::string h = board_html(spec, match(), "q1", skin());
  CHECK(has(h, "--bw:320;--bh:64") && has(h, "/skin/q1/p/rank.png") && has(h, "--x:88;--y:0"));
  CHECK(!has(h, "lacking") && !has(h, "../x") && !has(h, "nowhere"));
  CHECK(has(h, "--w:8;--h:16;--sheet:url(/skin/q1/p/thin.png)") && has(h, "&lt;frag&gt;") &&
        has(h, "class=\"t sh\""));
  CHECK(has(board_html(spec, match(), "q2", skin()), "watching: cam"));  // it has none: plain
  CHECK(board_html(spec, Status{}, "q1", skin()).empty());
}

TEST(hub_board_a_card_is_as_high_for_one_player_as_for_four_and_an_empty_one_keeps_the_room) {
  const auto least = [](const std::string& h) {
    const size_t at = h.find("--least:");
    return at == std::string::npos ? std::string() : h.substr(at, h.find_first_of(";\"", at) - at);
  };
  Status one;
  one.players = {player("a", 1, 9, "")};
  const std::string h = board_html(HubSpec{}, one, "q1", skin(), 4);
  CHECK(!least(h).empty() && least(h) == least(board_html(HubSpec{}, match(), "q1", skin(), 4)));
  CHECK(least(h) == least(board_html(HubSpec{}, Status{}, "q1", skin(), 4)));
  CHECK(least(board_html(HubSpec{}, one, "q1", skin())).empty());
  // A game whose board is wide and low has the map's own shape all the same.
  HubSpec low;
  low.stills.board = [](std::string_view, const Status&, BoardSheet& out) {
    out.width = 640;
    out.height = 90;
    return true;
  };
  CHECK(least(board_html(low, one, "q1", skin(), 4)).rfind("--least:0.56", 0) == 0);
}

TEST(hub_board_beside_a_picture_every_name_says_whose_it_is) {
  HubSpec spec;
  spec.stills.board = [](std::string_view, const Status&, BoardSheet& out) {
    for (const char* text : {"red  high ", "someone with a", "highest"}) {
      BoardItem i;
      i.kind = BoardItem::Kind::letters;
      i.text = text;
      out.items.push_back(i);
    }
    return true;
  };
  Status s;
  s.players = {player("high", 9, 9, "red"), player("someone with a long name", 3, 9, "")};
  const GameSkin look = skin();
  const std::string h = side_scores(spec, s, "q1", &look);
  CHECK(has(h, "id=\"live-score\"") && !has(h, "/still/"));
  CHECK(has(h, "data-p=\"68696768\""));                        // "high", his team before it
  CHECK(has(h, "data-p=\"736f6d656f6e6520776974682061206c"));  // cut short, whole here
  size_t marks = 0;
  for (size_t at = h.find("data-p"); at != std::string::npos; at = h.find("data-p", at + 1))
    marks++;
  CHECK(marks == 2);                                              // "highest" is nobody
  const std::string plain = side_scores(spec, s, "q1", nullptr);  // no look: the table
  CHECK(has(plain, "Scoreboard") && has(plain, "<tr data-p=\"68696768\">"));
}

TEST(hub_board_the_followed_players_bar_goes_over_his_row_and_no_farther) {
  // A backdrop, two teams' panels side by side, a box behind a name, and letters twice as high as
  // wide: the bar is the panel's width, from its left edge.
  HubSpec spec;
  spec.stills.board = [](std::string_view, const Status&, BoardSheet& out) {
    const auto fill = [&out](float x, float y, float w, float h) {
      BoardItem i;
      i.kind = BoardItem::Kind::fill;
      i.x = x, i.y = y, i.w = w, i.h = h;
      out.items.push_back(i);
    };
    fill(0, 0, 320, 200);
    fill(20, 20, 130, 100);
    fill(170, 20, 125, 100);
    fill(40, 40, 60, 16);
    for (const auto& [x, name] : {std::pair{40.f, "high"}, std::pair{180.f, "low"}}) {
      BoardItem i;
      i.x = x, i.y = 40, i.w = 8, i.h = 16;
      i.text = name;
      out.items.push_back(i);
    }
    return true;
  };
  std::string h = board_html(spec, match(), "q1", skin());
  CHECK(has(h, "--x:40;--y:40;--w:8;--h:16;--rx:20;--rw:130"));
  CHECK(has(h, "--x:180;--y:40;--w:8;--h:16;--rx:170;--rw:125"));
  // A board with no panel: as far as what is on it goes. The plain one is in the middle.
  const BoardSheet plain = plain_board(HubSpec{}, match());
  h = board_html(HubSpec{}, match(), "q1", skin());
  const BoardItem* name = item(plain, "high");
  CHECK(name != nullptr && has(h, "--rx:") && has(h, "--rw:"));
  const size_t at = h.find("--rx:");
  const float from = std::stof(h.substr(at + 5)), wide = std::stof(h.substr(h.find("--rw:") + 5));
  CHECK(name != nullptr && from >= 8 && from < name->x);
  CHECK(from + wide <= static_cast<float>(plain.width) - 8);
}
