// QUAKE II'S SCOREBOARDS AS LAYOUT PROGRAMS (q2_layout.hpp's language), written from the players
// alone, so the server that sends one to a player and the hub that shows a server's record write
// the same board:
//
// - THE BLOCKS (deathmatch and co-op): columns of `column` blocks 32 px apart from `yv 32`, the
//   next column 160 px on; each a `client` block (name, score, ping, minutes), a dog tag's picture
//   behind the ones that have one. The rows come in the order they are shown.
// - CAPTURE THE FLAG'S: a column a side, red at the left: its banner (the picture the stat
//   `banner` holds), its frags and players, its captures (the stat `captures`), then a `ctf` row a
//   player 8 px apart from `yv 42`, the small flag beside one who carries it; under the longer
//   column the watchers, two to a line; `..and N more` where a side had more than it shows.
//
// A program longer than `most` letters stops before the block that would not fit.
//
// ge:summary Quake II's scoreboards written as layout programs from the players alone
// ge:keywords q2 scoreboard score-blocks layout-program client-block ctf-board tag1 captures
// ge:keywords q2_score_blocks q2_ctf_board
// ge:skill ui shooter
// ge:test tests/shooters_edge_q2_hub_board_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace shooters_edge::hud {

struct Q2ScoreBlock {
  int client = 0;  // his number, whose name the reader looks up
  int score = 0, ping = 0, minutes = 0;
  const char* tag = nullptr;  // the picture behind the block ("tag1"); null none
};
std::string q2_score_blocks(std::span<const Q2ScoreBlock> rows, int column, size_t most);

struct Q2CtfRow {
  int client = 0, score = 0, ping = 0;
  int carries = 0;  // the flag he carries: 0 none, 1 red, 2 blue
};
struct Q2CtfBoard {
  std::array<std::vector<Q2CtfRow>, 2> sides;  // red, blue; best first
  std::array<int, 2> frags{};                  // a side's sum
  std::array<int, 2> banner{}, captures{};     // the stats that hold a side's
  std::vector<Q2CtfRow> watching;
};
// `rows`: the most a side shows. `most_more`: the letters kept for the `..and N more` lines.
std::string q2_ctf_board(const Q2CtfBoard& b, int rows, size_t most, size_t most_more);

}  // namespace shooters_edge::hud
