// THE MULTIPLAYER SCOREBOARD: what the scores key shows in a match and what a dead player sees.
// The model is every game's: a row a player (frags, ping, loss, minutes, colours, team), the
// order (every player by frags, the most first, a tie in slot order; spectators last) and the
// teams (their pings' lowest, mean and highest, frags and players, sorted by frags). The drawing is
// the game's own board (`ClassicBoard`), reached through the game's classic pages
// (`ClassicPages::board`) when its own pictures are open (Quake's:
// games/q1/menu/q1_scoreboard.hpp), and else the shell's modern board (score_modern.hpp). Quake III
// Arena draws its own from its own rows (games/q3/hud/q3_scoreboard.hpp).
//
// ge:summary The multiplayer scoreboard's model, drawn by the game's own board or the shell's
// ge:keywords scoreboard scores showscores ranking frags ping packet-loss team teamplay spectator
// ge:keywords colour-box topcolor bottomcolor large-game scorebar classic-board tab
// ge:skill ui
// ge:test tests/shooters_edge_scoreboard_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "hud/scoreboard.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::menu {

// One player as the board lists him (the engine's model: name, score, ping, loss, minutes, team,
// spectator, local), and one team as the teams' board lists it.
using ScoreRow = ge::hud::ScoreRow;
using TeamRow = ge::hud::TeamSummary;
// A player's colours, 0..15, which only the classic games' boards draw, and whether the player
// muted him (client/chat/voices_heard.hpp).
struct RowColours {
  int top = 0, bottom = 0;
  bool muted = false;
};
struct Scoreboard {
  std::vector<ScoreRow> rows;       // by slot
  std::vector<RowColours> colours;  // the rows' colours, by the same position (may be shorter)
  bool teamplay = false;
  // Whether the rows tell a loss and the minutes: a server's status record may not, and a column
  // nobody fills is left out with its heading (the hub's board, client/hud/hub_board.hpp).
  bool tells_loss = true, tells_minutes = true;
  int minutes = 0, seconds = 0;  // the map's clock, for the scorebar
  void add(ScoreRow row, RowColours c = {}) {
    colours.resize(rows.size());
    rows.push_back(std::move(row));
    colours.push_back(c);
  }
  RowColours colour(size_t row) const { return row < colours.size() ? colours[row] : RowColours{}; }
};
// Where a board drew a player's name: his place in `Scoreboard::rows`.
struct BoardName {
  size_t row = 0;
  ge::ui::Rect at;
};
// What the board keeps between frames: the large game, once on, stays on.
struct BoardView {
  bool large = false;
  // As the original draws it, its faults too (the classic look, r_quality 0): Quake's loss under a
  // spectator's "(spectator)".
  bool as_made = false;
  // For a pointer (DEMOS' board): the row lit under it (-1 none), and the names this frame drew.
  int lit = -1;
  std::vector<BoardName>* names = nullptr;
};
// The rows in the board's order (the engine's `order_rows`): frags, the most first, a tie in slot
// order; spectators last.
std::vector<size_t> score_order(const Scoreboard& b);
// The teams of the players with a team (spectators left out), in the order they first appear,
// sorted by frags, the most first (the engine's `sum_teams`).
std::vector<TeamRow> team_rows(const Scoreboard& b);
// The palette index a player's colour fills with.
int colour_index(int colour);

// A GAME'S OWN BOARD, drawn over a `width` x `height` frame in its pictures (`art`).
struct ClassicBoard {
  void (*players)(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                  const Scoreboard& b, BoardView& view);
  void (*teams)(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                const Scoreboard& b, BoardView& view);
  void (*scorebar)(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                   const Scoreboard& b, float bar_unit);
  void (*spectator)(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                    float bar_unit);
};

// The players' board over a `width` x `height` frame.
void draw_scoreboard(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                     const Scoreboard& b, BoardView& view);
// The teams' board, then the players' (the players' alone without teamplay).
void draw_team_scoreboard(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                          const Scoreboard& b, BoardView& view);
// The scorebar in the status bar's place, with the map's clock (`bar_unit` as
// `draw_solo_scorebar`'s).
void draw_scorebar(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                   const Scoreboard& b, float bar_unit = 0);
// A spectator following nobody: the game's strip in the status bar's place with what he is and
// how to follow a player (attack); the modern look draws nothing there.
void draw_spectator_bar(ge::ui::DrawList& dl, const ClassicArt& art, int width, int height,
                        float bar_unit = 0);

}  // namespace shooters_edge::menu
