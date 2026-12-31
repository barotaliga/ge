// DEMOS' scores on the game's own scoreboard (recorded_board.hpp).
//
// ge:summary A recording's kept scores as a scoreboard, and the game's own board drawn with them
// ge:keywords recorded-board demos scoreboard own-board
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include "shooters_edge/menu/recorded_board.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "shooters_edge/menu/classic_pages.hpp"

namespace shooters_edge::menu {

namespace {

constexpr int64_t kTeamLines = 12, kLines = 14;  // the players a game's own boards have room for

}  // namespace

Scoreboard recorded_board(const ge::replay::RecordingFacts& f) {
  const auto figure = [](int32_t told) { return told == ge::replay::kNoFigure ? 0 : told; };
  Scoreboard out;
  out.teamplay = f.teamplay;
  if (const int64_t seconds = f.duration_ms / 1000; seconds > 0) {
    out.minutes = static_cast<int>(seconds / 60);
    out.seconds = static_cast<int>(seconds % 60);
  }
  for (const ge::replay::RecordedPlayer& p : f.players) {
    ScoreRow row;
    row.name = p.name;
    if (f.teamplay) row.team = p.team;
    row.score = figure(p.score);
    row.ping_ms = figure(p.ping);
    row.minutes = figure(p.minutes);
    row.spectator = p.spectator;
    out.add(std::move(row), {.top = p.top, .bottom = p.bottom});
  }
  return out;
}

bool draw_recorded_board(ge::ui::DrawList& list, const ge::ui::Rect& box, const ClassicArt& art,
                         const ge::replay::RecordingFacts& f, int lit,
                         std::vector<ge::replay::RecordingName>& names) {
  if (art.pages == nullptr || art.pages->board == nullptr) return false;
  const auto played = std::ranges::count_if(
      f.players, [](const ge::replay::RecordedPlayer& p) { return !p.spectator; });
  if (played == 0 || played > (f.teamplay ? kTeamLines : kLines)) return false;
  std::vector<BoardName> drawn;
  BoardView view{.lit = lit, .names = &drawn};
  const auto draw = f.teamplay ? draw_team_scoreboard : draw_scoreboard;
  // A game's board is laid over a whole screen: here that screen is the box.
  ge::ui::DrawList screen;
  const int width = static_cast<int>(box.w), height = static_cast<int>(box.h);
  screen.begin(width, height);
  draw(screen, art, width, height, recorded_board(f), view);
  for (const ge::ui::Cmd& c : screen.cmds()) {
    if (c.kind != ge::ui::CmdKind::box) continue;  // its pictures and letters
    ge::ui::Box moved = c.box;
    moved.rect.x += box.x;
    moved.rect.y += box.y;
    list.box(moved);
  }
  for (const BoardName& n : drawn)  // the rows stand as the players do
    names.push_back({n.row, {n.at.x + box.x, n.at.y + box.y, n.at.w, n.at.h}});
  return true;
}

}  // namespace shooters_edge::menu
