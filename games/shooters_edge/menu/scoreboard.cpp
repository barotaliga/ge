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

// The game's own board when the art is a classic game's pictures and its pages draw one.
const ClassicBoard* board_of(const ClassicArt& art) {
  if (art.glyphs.empty() || art.pages == nullptr) return nullptr;
  return art.pages->board;
}

}  // namespace

int colour_index(int colour) { return std::clamp(colour, 0, 13) * 16 + 8; }

std::vector<size_t> score_order(const Scoreboard& b) {
  std::vector<size_t> order;
  ge::hud::order_rows(b.rows, order);
  return order;
}

std::vector<TeamRow> team_rows(const Scoreboard& b) {
  std::vector<TeamRow> teams;
  ge::hud::sum_teams(b.rows, teams);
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
