// The scores over the map's picture: board.hpp says what they are.
//
// ge:summary The hub's boards: a sheet of placed items as HTML, and the plain board's rows
// ge:keywords hub scoreboard board_html plain_board team-totals placed-items
// ge:skill net ui
// ge:test tests/hub_board_test.cpp
#include "hub/board.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "hub/card.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/skin.hpp"
#include "hub/stills.hpp"

namespace ge::hub {

namespace gn = ge::net;

namespace {

constexpr int kCell = 8;             // a letter's cell on the plain board
constexpr int kRow = 10;             // a row's height there
constexpr int kMargin = 8;           // round the plain board
constexpr int kLeastWidth = 200;     // so a duel's letters stay the size of a crowd's
constexpr size_t kNameCells = 20;    // a longer name is cut on the plain board
constexpr size_t kTeamCells = 4;     // a longer team too
constexpr int kFragsCells = 5;       // the box behind the frags
constexpr uint32_t kBox = 0x5f4f3f;  // its colour when neither the player nor his team has one

bool watches(const gn::StatusPlayer& p) {
  return (p.flags & (gn::kPlayerSpectator | gn::kPlayerViewer)) != 0;
}

bool anybody(const gn::Status& s) {
  return std::any_of(s.players.begin(), s.players.end(),
                     [](const gn::StatusPlayer& p) { return !watches(p); });
}

std::string cut(const std::string& text, size_t cells) { return text.substr(0, cells); }

// The plain board built row by row, its columns' left edges in units.
struct Plain {
  BoardSheet sheet;
  int ping = 0, frags = 0, team = 0, name = 0;  // the columns
  int y = kMargin;

  void letters(int x, std::string text, bool alt = false) {
    BoardItem i;
    i.x = static_cast<float>(x);
    i.y = static_cast<float>(y);
    i.text = std::move(text);
    i.alt = alt;
    sheet.items.push_back(std::move(i));
  }
  void fill(int x, int top, int w, int h, uint32_t rgb, float alpha) {
    BoardItem i;
    i.kind = BoardItem::Kind::fill;
    i.x = static_cast<float>(x);
    i.y = static_cast<float>(top);
    i.w = static_cast<float>(w);
    i.h = static_cast<float>(h);
    i.rgb = rgb;
    i.alpha = alpha;
    sheet.items.push_back(std::move(i));
  }
  // The frags in the middle of their box.
  void score(int32_t value, uint32_t rgb) {
    const std::string text = std::to_string(value);
    fill(frags, y - 1, kFragsCells * kCell, kRow, rgb ? rgb : kBox, 1);
    letters(frags + (kFragsCells * kCell - static_cast<int>(text.size()) * kCell) / 2, text);
  }
  // `text` ending where the pings end.
  void right(const std::string& text) {
    letters(frags - kCell - static_cast<int>(text.size()) * kCell, text);
  }
};

uint32_t team_colour(const gn::Status& s, const std::string& team) {
  for (const gn::StatusTeam& t : s.teams) {
    if (t.name == team) return t.colour;
  }
  return 0;
}

std::string number(float v) {
  char out[32];
  std::snprintf(out, sizeof out, "%.6g", static_cast<double>(v));
  return out;
}

bool drawable(const BoardItem& i, const GameSkin& skin) {
  if (!std::isfinite(i.x) || !std::isfinite(i.y) || !std::isfinite(i.alpha)) return false;
  if (!(i.w > 0 && i.h > 0) || !std::isfinite(i.w) || !std::isfinite(i.h)) return false;
  if (i.kind == BoardItem::Kind::letters) return !i.text.empty();
  if (i.kind == BoardItem::Kind::picture)
    return skin_picture_name(i.text) && skin.pictures.count(i.text) != 0;
  return true;
}

// The player whose name `i` is or ends with (a board may set his team before it, may cut a long
// name short and may put spaces after it): his raw name in hex, "" for any other letters.
std::string whose(const gn::Status& s, const BoardItem& i) {
  constexpr size_t kCutFrom = 8;  // no name is cut shorter than this
  if (i.kind != BoardItem::Kind::letters) return "";
  std::string_view text = i.text;
  while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
  const std::string* best = nullptr;
  size_t most = 0;
  for (const gn::StatusPlayer& p : s.players) {
    const std::string_view name = p.name;
    for (size_t n = name.size(); n > most && n >= std::min(name.size(), kCutFrom); n--) {
      if (!text.ends_with(name.substr(0, n))) continue;
      if (n < text.size() && text[text.size() - n - 1] != ' ') continue;
      best = &p.name;
      most = n;
      break;
    }
  }
  return best ? player_mark(*best) : std::string();
}

// From where to where a player's row goes: the marking of the one the picture follows lies there.
struct RowSpan {
  float from = 0, to = 0;
};

// The panel the row `i` stands on: the widest box under it that is no backdrop of the whole sheet,
// at least a third of the sheet wide (a narrower one is a box behind a number or a name). A board
// with no panel: as far as anything on it goes, the sheet's own edges left out.
RowSpan row_span(const BoardSheet& sheet, const BoardItem& i) {
  const auto whole = static_cast<float>(sheet.width);
  RowSpan panel, all{whole, 0};
  const float middle = i.y + i.h / 2;
  for (const BoardItem& b : sheet.items) {
    const bool letters = b.kind == BoardItem::Kind::letters;
    const float w = letters ? b.w * static_cast<float>(b.text.size()) : b.w;
    if (!(w > 0) || w >= whole) continue;
    const float from = std::max(b.x, 0.f), to = std::min(b.x + w, whole);
    all = {std::min(all.from, from), std::max(all.to, to)};
    if (letters || w * 3 < whole || w <= panel.to - panel.from) continue;
    if (b.x <= i.x && i.x < b.x + w && b.y <= middle && middle < b.y + b.h) panel = {from, to};
  }
  return panel.to > panel.from ? panel : all;
}

std::string item_html(const BoardItem& i, std::string_view game, const GameSkin& skin,
                      const std::string& player, const RowSpan& row) {
  std::string style =
      "--x:" + number(i.x) + ";--y:" + number(i.y) + ";--w:" + number(i.w) + ";--h:" + number(i.h);
  char rgb[16];
  std::snprintf(rgb, sizeof rgb, "#%06x", i.rgb & 0xffffffu);
  const std::string fine = fine_tag(skin);
  if (!player.empty()) style += ";--rx:" + number(row.from) + ";--rw:" + number(row.to - row.from);
  if (i.alpha < 1) style += ";opacity:" + number(std::max(i.alpha, 0.0f));
  switch (i.kind) {
    case BoardItem::Kind::letters:
      if (i.coloured && skin.tint) style += ";--c:" + std::string(rgb);
      if (skin_picture_name(i.sheet) && skin.pictures.count(i.sheet) != 0)
        style += ";--sheet:url(/skin/" + std::string(game) + "/p/" + i.sheet + ".png" + fine + ")";
      return "<span class=\"" + std::string(i.shadow ? "t sh" : "t") + "\"" +
             (player.empty() ? "" : " data-p=\"" + player + "\"") + " style=\"" + style + "\">" +
             letters_html(&skin, i.text, i.alt) + "</span>";
    case BoardItem::Kind::picture:
      return "<img alt=\"\" src=\"/skin/" + html_escape(game) + "/p/" + i.text + ".png" + fine +
             "\" style=\"" + style + "\">";
    case BoardItem::Kind::fill:
      break;
  }
  return "<i class=\"f\" style=\"" + style + ";background:" + rgb + "\"></i>";
}

}  // namespace

BoardSheet plain_board(const HubSpec& spec, const gn::Status& s) {
  std::vector<const gn::StatusPlayer*> players, watching;
  size_t name_cells = 0;
  for (const gn::StatusPlayer& p : s.players) {
    (watches(p) ? watching : players).push_back(&p);
    if (!watches(p)) name_cells = std::max(name_cells, std::min(p.name.size(), kNameCells));
  }
  std::stable_sort(players.begin(), players.end(), [&](const auto* a, const auto* b) {
    return spec.score_low_first ? a->score < b->score : a->score > b->score;
  });
  std::vector<const gn::StatusTeam*> teams;
  teams.reserve(s.teams.size());
  for (const gn::StatusTeam& t : s.teams) teams.push_back(&t);
  std::stable_sort(teams.begin(), teams.end(), [&](const auto* a, const auto* b) {
    return spec.score_low_first ? a->score < b->score : a->score > b->score;
  });
  const bool by_team = card_teams(s);

  // Ping (four cells), frags, the team when there are teams, the name; the block in the middle.
  Plain b;
  const int columns = (4 + 1 + kFragsCells + 1 + static_cast<int>(name_cells) +
                       (by_team ? static_cast<int>(kTeamCells) + 1 : 0)) *
                      kCell;
  b.sheet.width = std::max(columns + 2 * kMargin, kLeastWidth);
  b.ping = (b.sheet.width - columns) / 2;
  b.frags = b.ping + 5 * kCell;
  b.team = b.frags + (kFragsCells + 1) * kCell;
  b.name = by_team ? b.team + (static_cast<int>(kTeamCells) + 1) * kCell : b.team;

  if (by_team && !teams.empty()) {
    for (const gn::StatusTeam* t : teams) {
      b.score(t->score, t->colour);
      b.letters(b.team, cut(t->name, kTeamCells + 1 + name_cells));
      b.y += kRow;
    }
    b.fill(b.ping, b.y + 2, columns, 1, 0xffffff, 0.35f);
    b.y += 6;
  }
  for (const gn::StatusPlayer* p : players) {
    b.right((p->flags & gn::kPlayerBot) ? "bot" : std::to_string(std::min<int>(p->ping_ms, 9999)));
    b.score(p->score, p->colour ? p->colour : team_colour(s, p->team));
    if (by_team) b.letters(b.team, cut(p->team, kTeamCells));
    b.letters(b.name, cut(p->name, kNameCells));
    b.y += kRow;
  }
  if (!watching.empty()) {
    // One line of names, as many as fit it; the rest as a number.
    const size_t room = static_cast<size_t>((b.sheet.width - 2 * kMargin) / kCell);
    std::string line = "watching:";
    size_t said = 0;
    for (; said < watching.size(); said++) {
      const std::string& who = watching[said]->name;
      const size_t rest = said + 1 < watching.size() ? 5 : 0;  // " +123" kept free
      if (line.size() + 1 + who.size() + rest > room) break;
      line += " " + who;
    }
    if (said < watching.size()) line += " +" + std::to_string(watching.size() - said);
    b.y += 4;
    b.letters((b.sheet.width - static_cast<int>(line.size()) * kCell) / 2, line, true);
    b.y += kRow;
  }
  b.sheet.height = b.y + kMargin;
  return b.sheet;
}

namespace {

BoardSheet sheet_of(const HubSpec& spec, const gn::Status& s, std::string_view game) {
  BoardSheet sheet;
  if (!spec.stills.board || !spec.stills.board(game, s, sheet) || sheet.width <= 0 ||
      sheet.height <= 0) {
    sheet = plain_board(spec, s);
  }
  return sheet;
}

// The height of the game's board for `players` players, as a share of its width: the taller of a
// free-for-all's and a team match's, with somebody watching, and never lower than the map's still
// is (16:9): a game whose board is wide and low still shows its map, on a card like the others'.
float least_height(const HubSpec& spec, const gn::Status& s, std::string_view game, int players) {
  float least = 9.f / 16.f;
  for (const bool teams : {false, true}) {
    gn::Status like;
    like.keys = s.keys;  // which game and version it is of
    like.map = s.map;
    like.phase = gn::StatusPhase::playing;
    like.mode = teams ? "2on2" : "ffa";
    if (teams) like.teams = {{"red", 0, 0xaa0000}, {"blue", 0, 0x0000aa}};
    for (int i = 0; i <= players; i++) {
      gn::StatusPlayer p;
      p.name = "player";
      if (i == players) p.flags = gn::kPlayerSpectator;
      if (teams && i < players) p.team = i % 2 ? "blue" : "red";
      like.players.push_back(p);
    }
    const BoardSheet b = sheet_of(spec, like, game);
    least = std::max(least, static_cast<float>(b.height) / static_cast<float>(b.width));
  }
  return least;
}

}  // namespace

std::string board_html(const HubSpec& spec, const gn::Status& s, std::string_view game,
                       const GameSkin& skin, int least_players) {
  const bool empty = !anybody(s);
  if (empty && least_players <= 0) return "";
  BoardSheet sheet;
  if (empty) {
    sheet.height = 1;  // no scores: only the height the other cards have
  } else {
    sheet = sheet_of(spec, s, game);
  }
  std::string h =
      "<div class=\"board\" role=\"group\" aria-label=\"scores\"><div class=\"sheet" +
      std::string(skin.smooth || skin.fine > 0 ? "" : " crisp") +
      "\" style=\"--bw:" + std::to_string(sheet.width) + ";--bh:" + std::to_string(sheet.height) +
      (least_players > 0 ? ";--least:" + number(least_height(spec, s, game, least_players))
                         : std::string()) +
      "\">";
  for (const BoardItem& i : sheet.items) {
    if (!drawable(i, skin)) continue;
    const std::string player = whose(s, i);
    h += item_html(i, game, skin, player, player.empty() ? RowSpan{} : row_span(sheet, i));
  }
  return h + "</div></div>";
}

std::string side_scores(const HubSpec& spec, const gn::Status& s, std::string_view game,
                        const GameSkin* skin) {
  const std::string board = skin ? board_html(spec, s, game, *skin) : std::string();
  return "<div id=\"live-score\">" +
         (board.empty() ? "<h3>Scoreboard</h3>" + scoreboard_html(spec, s, skin) : board) +
         "</div>";
}

std::string match_picture(const HubSpec& spec, const Stills* stills, const gn::Status& s,
                          std::string_view game, const GameSkin* skin, const std::string& word,
                          int least_players) {
  const std::string board = skin ? board_html(spec, s, game, *skin, least_players) : std::string();
  const bool still = skin && stills && stills->ask(game, s.map) == StillState::ready;
  return "<div class=\"map" + std::string(still ? " shot" : "") + (board.empty() ? "" : " scored") +
         "\" style=\"--h:" + std::to_string(map_hue(s.map)) +
         (still ? ";--shot:url(/still/" + std::string(game) + "/" + s.map + ".jpg)"
                : std::string()) +
         "\"><span class=\"mapname\">" + letters_html(skin, s.map, true) +
         "</span><span class=\"phase" + (s.phase == gn::StatusPhase::playing ? " live" : "") +
         "\">" + letters_html(skin, word) + "</span>" + board + "</div>";
}

}  // namespace ge::hub
