// QUAKE II'S BOARD FOR A RECORDING'S LISTING (client/demos/demo_board.hpp's `demo_board`): a server
// sends every player's score only as the rows of its scoreboard layout, so the layout is read for
// them: `client` a row of a deathmatch board (slot, score, ping, minutes), `ctf` one of a team
// board (slot, score, ping), the two teams' own scores the stats of its status bar. A server of
// ours, or a recording of every player, tells the scores each frame, and those stand. And who has
// the quad
// (`demo_power`).
//
// ge:summary Quake II's scores for a recording's listing, read off the scoreboard layout it sends
// ge:keywords q2 demo-board layout client ctf score ping minutes scoreboard listing demo_power quad
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_board_test.cpp
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo_board.hpp"
#include "shooters_edge/games/q2/client/q2_demo.hpp"
#include "shooters_edge/games/q2/client/q2_demo_board.hpp"

namespace shooters_edge::client {

namespace {

// The layout's words, one at a time; a quoted text is one word.
struct Words {
  std::string_view text;
  std::string_view next() {
    while (!text.empty() && static_cast<unsigned char>(text.front()) <= ' ') text.remove_prefix(1);
    if (text.empty()) return {};
    const bool quoted = text.front() == '"';
    if (quoted) text.remove_prefix(1);
    size_t n = 0;
    while (n < text.size() && (quoted ? text[n] != '"' : static_cast<unsigned char>(text[n]) > ' '))
      n++;
    const std::string_view word = text.substr(0, n);
    text.remove_prefix(n < text.size() ? n + 1 : n);
    return word;
  }
  int number() { return std::atoi(std::string(next()).c_str()); }
};

menu::ScoreRow* row_of(DemoBoard& b, const std::string& name) {
  for (menu::ScoreRow& r : b.board.rows)
    if (r.name == name) return &r;
  return nullptr;
}

}  // namespace

bool q2_board_rows(std::string_view layout, std::vector<Q2BoardRow>& out) {
  out.clear();
  Words w{layout};
  for (std::string_view word = w.next(); !word.empty(); word = w.next()) {
    const bool team_row = word == "ctf";
    if (word != "client" && !team_row) continue;
    w.next(), w.next();  // where it is drawn
    Q2BoardRow r{.slot = w.number(), .score = w.number(), .ping = w.number()};
    if (!team_row) r.minutes = w.number();
    out.push_back(r);
  }
  return !out.empty();
}

void q2_demo_board(const DemoState& s, DemoBoard& b) {
  // Quake II's `deathmatch 0` with one seat is a campaign: its layouts are the help computer's.
  bool told = false;
  std::vector<Q2BoardRow> rows;
  q2_board_rows(s.layout, rows);
  for (const Q2BoardRow& row : rows) {
    if (row.slot < 0 || row.slot >= static_cast<int>(s.names.size())) continue;
    menu::ScoreRow* r = row_of(b, s.names[static_cast<size_t>(row.slot)]);
    if (r == nullptr) continue;
    told = true;
    if (!s.scores_told) r->score = row.score;
    r->ping_ms = row.ping;
    if (row.minutes >= 0) r->minutes = row.minutes;
  }
  // With no layout up yet the one player whose score is known is the recording's own, or the one
  // it rides with.
  const int shown = s.chased >= 0 ? s.chased : s.player;
  if (!told && !s.scores_told && shown >= 0 && shown < static_cast<int>(s.names.size()))
    if (menu::ScoreRow* r = row_of(b, s.names[static_cast<size_t>(shown)]))
      r->score = s.q2_stats[14];
}

// Its power for a recording's moments (`demo_power`), read off the glow on the player.
const char* q2_demo_power(const DemoState& s, int slot) {
  constexpr uint32_t kQuadGlow = 0x8000;
  const auto k = static_cast<size_t>(slot);
  if (k >= s.players.size() || !s.players[k].present) return nullptr;
  return (static_cast<uint32_t>(s.players[k].effects) & kQuadGlow) != 0 ? "quad" : nullptr;
}

}  // namespace shooters_edge::client
