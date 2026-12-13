// The multiplayer scoreboard's model and its drawing by the game's own board or the shell's
// (scoreboard.hpp).
//
// ge:summary The scoreboard's order and teams, drawn by the game's own board
// ge:summary or the shell's modern one
// ge:keywords draw_scoreboard draw_team_scoreboard draw_scorebar score_order team_rows
// ge:keywords colour_index board_of classic-board
// ge:skill ui
// ge:test tests/shooters_edge_scoreboard_test.cpp
#include "shooters_edge/menu/scoreboard.hpp"

#include <algorithm>
#include <string_view>

#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/score_modern.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

std::string clipped(std::string_view s, size_t n) { return std::string(s.substr(0, n)); }

// The game's own board when the art is a classic game's pictures and its pages draw one.
const ClassicBoard* board_of(const ClassicArt& art) {
  if (art.glyphs.empty() || art.pages == nullptr) return nullptr;
  return art.pages->board;
}

}  // namespace

int colour_index(int colour) { return std::clamp(colour, 0, 13) * 16 + 8; }

std::vector<size_t> score_order(const Scoreboard& b) {
  std::vector<size_t> out(b.rows.size());
  for (size_t i = 0; i < out.size(); i++) out[i] = i;
  // A spectator counts as -999 frags, so he sinks below every player.
  const auto key = [&b](size_t i) { return b.rows[i].spectator ? -999 : b.rows[i].frags; };
  std::stable_sort(out.begin(), out.end(), [&](size_t a, size_t c) { return key(a) > key(c); });
  return out;
}

std::vector<TeamRow> team_rows(const Scoreboard& b) {
  std::vector<TeamRow> teams;
  std::vector<int> total_ping;
  std::string own;
  for (const ScoreRow& r : b.rows)
    if (r.self && !r.spectator) own = clipped(r.team, 16);
  for (const ScoreRow& r : b.rows) {
    if (r.spectator || r.name.empty() || r.team.empty()) continue;
    const std::string name = clipped(r.team, 16);
    size_t t = 0;
    while (t < teams.size() && teams[t].team != name) t++;
    if (t == teams.size()) {
      TeamRow row;
      row.team = name;
      row.self = name == own;
      teams.push_back(row);
      total_ping.push_back(0);
    }
    TeamRow& row = teams[t];
    row.frags += r.frags;
    row.players++;
    row.low = std::min(row.low, r.ping);
    row.high = std::max(row.high, r.ping);
    total_ping[t] += r.ping;
  }
  for (size_t t = 0; t < teams.size(); t++)
    teams[t].mean = teams[t].players > 0 ? total_ping[t] / teams[t].players : 999;
  // An exchange sort: each later team with strictly more frags is swapped into the place.
  for (size_t i = 0; i < teams.size(); i++)
    for (size_t j = i + 1; j < teams.size(); j++)
      if (teams[j].frags > teams[i].frags) std::swap(teams[i], teams[j]);
  return teams;
}

void draw_scoreboard(ui::DrawList& dl, const ClassicArt& art, int width, int height,
                     const Scoreboard& b, BoardView& view) {
  if (const ClassicBoard* g = board_of(art)) return g->players(dl, art, width, height, b, view);
  draw_modern_board(dl, width, height, b, false);
}

void draw_team_scoreboard(ui::DrawList& dl, const ClassicArt& art, int width, int height,
                          const Scoreboard& b, BoardView& view) {
  if (const ClassicBoard* g = board_of(art)) return g->teams(dl, art, width, height, b, view);
  draw_modern_board(dl, width, height, b, true);
}

void draw_scorebar(ui::DrawList& dl, const ClassicArt& art, int width, int height,
                   const Scoreboard& b, float bar_unit) {
  // The modern board's header carries the clock.
  if (const ClassicBoard* g = board_of(art)) g->scorebar(dl, art, width, height, b, bar_unit);
}

void draw_spectator_bar(ui::DrawList& dl, const ClassicArt& art, int width, int height,
                        float bar_unit) {
  if (const ClassicBoard* g = board_of(art)) g->spectator(dl, art, width, height, bar_unit);
}

}  // namespace shooters_edge::menu
