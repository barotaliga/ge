// Quake's scoreboard in its own pictures and glyph sheet (q1_scoreboard.hpp).
//
// ge:summary Quake's players' and teams' boards, its scorebar and spectator strip, classic screen
// ge:keywords q1 scoreboard ranking colour-box rules header large-game scorebar spectator-bar
// ge:skill ui
// ge:test tests/shooters_edge_scoreboard_test.cpp
#include "shooters_edge/q1/menu/q1_scoreboard.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/level_screens.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

constexpr float kHeaderY = 24, kFirstRow = 40;
constexpr float kLastRow = 190;  // no row below the screen's height less 10
constexpr float kBarY = 176;
constexpr float kPlainX = 16, kTeamsX = 4, kTeamBoardX = 36;
constexpr size_t kNameChars = 15, kTeamChars = 4;

ui::Color fill_of(const ClassicArt& art, int colour) { return art.colour(colour_index(colour)); }

std::string clipped(std::string_view s, size_t n) { return std::string(s.substr(0, n)); }

// A rule of `n` glyphs (its two ends and the middles) from x; the x after it and its space.
float rule(const ClassicType& type, int n, float x, float y) {
  for (int i = 0; i < n; i++) {
    const uint8_t code = i == 0 ? 29 : i == n - 1 ? 31 : 30;
    type.glyph(code, x, y);
    x += 8;
  }
  return x + 8;
}

void rules(const ClassicType& type, std::initializer_list<int> widths, float x, float y) {
  for (int n : widths) x = rule(type, n, x, y);
}

void ranking(const ClassicPen& pen, const ClassicType& type) {
  if (const ui::Image* r = pen.art.find("ranking"))
    pen.picture(r, std::floor(160 - pen.art.width_of(*r) / 2), 0);
  else
    type.centred("RANKINGS", 8);
}

// The players' header, rule and rows from `y` (the header's row).
void player_rows(const ClassicPen& pen, const ClassicType& type, const Scoreboard& b,
                 BoardView& view, float y, bool teams) {
  const float x = teams ? kTeamsX : kPlainX;
  type.text(teams ? "ping pl time frags team name" : "ping pl time frags name", x, y);
  if (teams)
    rules(type, {4, 2, 4, 5, 4, 16}, x, y + 8);
  else
    rules(type, {4, 2, 4, 5, 16}, x, y + 8);
  y += 16;
  const float step = view.large ? 8.0f : 10.0f;
  for (size_t k : score_order(b)) {
    if (y > kLastRow) break;
    const ScoreRow& r = b.rows[k];
    const int ping = r.ping_ms < 0 || r.ping_ms > 999 ? 999 : r.ping_ms;
    type.text(padded(ping, 4), x, y);
    type.text(padded(std::clamp(r.loss_pct, 0, 100), 3), x + 32, y, r.loss_pct > 25);
    const float name_x = teams ? x + 192 : x + 152;
    if (r.spectator) {
      type.text("(spectator)", x + 40, y);
      type.text(clipped(r.name, kNameChars), name_x, y);
    } else {
      type.text(padded(std::max(r.minutes, 0), 4), x + 64, y);
      const float top_y = view.large ? y + 1 : y;
      pen.dl.rect(pen.at(x + 104, top_y, 40, y + 4 - top_y), fill_of(pen.art, b.colour(k).top));
      pen.dl.rect(pen.at(x + 104, y + 4, 40, 4), fill_of(pen.art, b.colour(k).bottom));
      type.text(padded(r.score, 3, 3), x + 112, y);
      if (r.local) {
        type.glyph(16, x + 104, y);
        type.glyph(17, x + 136, y);
      }
      if (teams) type.text(clipped(r.team, kTeamChars), x + 152, y);
      type.text(clipped(r.name, kNameChars), name_x, y);
    }
    if (y >= kLastRow) view.large = true;
    y += step;
  }
}

std::string three(int n) { return padded(n < 0 || n > 999 ? 999 : n, 3); }

void players(ui::DrawList& dl, const ClassicArt& art, int width, int height, const Scoreboard& b,
             BoardView& view) {
  const ClassicLayout l = classic_screen(width, height, 200, art.scores_scale, 1);
  const ClassicPen pen{dl, art, l};
  const ClassicType type{pen, true};
  ranking(pen, type);
  player_rows(pen, type, b, view, kHeaderY, b.teamplay);
}

void teams(ui::DrawList& dl, const ClassicArt& art, int width, int height, const Scoreboard& b,
           BoardView& view) {
  if (!b.teamplay) {
    players(dl, art, width, height, b, view);
    return;
  }
  const ClassicLayout l = classic_screen(width, height, 200, art.scores_scale, 1);
  const ClassicPen pen{dl, art, l};
  const ClassicType type{pen, true};
  ranking(pen, type);
  const float x = kTeamBoardX;
  type.text("low/avg/high team total players", x, kHeaderY);
  rules(type, {12, 4, 5, 7}, x, kHeaderY + 8);
  float y = kFirstRow;
  for (const TeamRow& t : team_rows(b)) {
    if (y > kLastRow) break;
    type.text(three(t.ping_low) + "/" + three(t.ping_mean) + "/" + three(t.ping_high), x, y);
    if (t.local) {
      type.glyph(16, x + 96, y);
      type.glyph(17, x + 136, y);
    }
    type.text(clipped(t.key, kTeamChars), x + 104, y);
    type.text(padded(t.score, 5), x + 144, y);
    type.text(padded(t.players, 5), x + 192, y);
    y += 8;
  }
  player_rows(pen, type, b, view, y + 8, true);
}

void scorebar(ui::DrawList& dl, const ClassicArt& art, int width, int height, const Scoreboard& b,
              float bar_unit) {
  const ClassicLayout l =
      classic_screen_on_foot(width, height, art.scores_scale > 0 ? art.scores_scale : bar_unit);
  const ClassicPen pen{dl, art, l};
  const ClassicType type{pen, true};
  if (const ui::Image* bar = art.find("scorebar"))
    pen.picture(bar, 0, kBarY);
  else
    dl.rect(pen.at(0, kBarY, 320, 24), ui::hex(0x000000, 0.75f));
  const int s = std::clamp(b.seconds, 0, 59);
  type.text("Time :" + padded(std::max(b.minutes, 0), 3) + ":" + std::to_string(s / 10) +
                std::to_string(s % 10),
            184, kBarY + 4);
}

void spectator(ui::DrawList& dl, const ClassicArt& art, int width, int height, float bar_unit) {
  const ClassicLayout l =
      classic_screen_on_foot(width, height, art.scores_scale > 0 ? art.scores_scale : bar_unit);
  const ClassicPen pen{dl, art, l};
  const ClassicType type{pen, true};
  if (const ui::Image* bar = art.find("scorebar"))
    pen.picture(bar, 0, kBarY);
  else
    dl.rect(pen.at(0, kBarY, 320, 24), ui::hex(0x000000, 0.75f));
  type.text("SPECTATOR MODE", 104, kBarY + 4);
  type.text("Press [ATTACK] for AutoCamera", 52, kBarY + 12);
}

}  // namespace

const ClassicBoard& q1_board() {
  static const ClassicBoard board{
      .players = players, .teams = teams, .scorebar = scorebar, .spectator = spectator};
  return board;
}

}  // namespace shooters_edge::menu
