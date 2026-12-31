// Quake II's scoreboards as layout programs: q2_score_blocks.hpp.
//
// ge:summary Quake II's score blocks and capture-the-flag board written in the layout language
// ge:keywords q2 scoreboard score-blocks layout-program ctf-board q2_score_blocks q2_ctf_board
// ge:skill ui shooter
// ge:test tests/shooters_edge_q2_hub_board_test.cpp
#include "shooters_edge/games/q2/hud/q2_score_blocks.hpp"

#include <algorithm>
#include <cstdio>

namespace shooters_edge::hud {

namespace {

constexpr int kColumn = 160;
constexpr int kFirstBlock = 32, kBlockHeight = 32;
constexpr int kFirstRow = 42, kRowHeight = 8;

std::string text(const char* format, auto... values) {
  char line[160];
  const int n = std::snprintf(line, sizeof line, format, values...);
  return std::string(line, static_cast<size_t>(std::clamp(n, 0, int(sizeof line) - 1)));
}

std::string ctf_row(const Q2CtfRow& r, int x, int y) {
  return text("ctf %d %d %d %d %d ", x, y, r.client, r.score, std::min(r.ping, 999));
}

}  // namespace

std::string q2_score_blocks(std::span<const Q2ScoreBlock> rows, int column, size_t most) {
  std::string out;
  for (size_t n = 0; n < rows.size(); n++) {
    const Q2ScoreBlock& b = rows[n];
    const int x = kColumn * (static_cast<int>(n) / column);
    const int y = kFirstBlock + kBlockHeight * (static_cast<int>(n) % column);
    std::string block;
    if (b.tag != nullptr) block = text("xv %d yv %d picn %s ", x + 32, y, b.tag);
    block += text("client %d %d %d %d %d %d ", x, y, b.client, b.score, std::min(b.ping, 9999),
                  b.minutes);
    if (out.size() + block.size() > most) break;
    out += block;
  }
  return out;
}

std::string q2_ctf_board(const Q2CtfBoard& b, int rows, size_t most, size_t most_more) {
  std::string out;
  const auto fits = [&](const std::string& more) {
    if (out.size() + more.size() > most) return false;
    out += more;
    return true;
  };
  for (int k = 0; k < 2; k++) {
    const auto side = static_cast<size_t>(k);
    const int x = k * kColumn;
    const std::string points =
        text("%4d/%-3d", b.frags[side], static_cast<int>(b.sides[side].size()));
    fits(text("if %d xv %d yv 8 pic %d endif xv %d yv 28 string \"%s\" xv %d yv 12 num 2 %d ",
              b.banner[side], x + 8, b.banner[side], x + 40, points.c_str(), k == 0 ? 98 : 256,
              b.captures[side]));
  }
  // Row by row, so a full board shows both sides' best.
  int lowest = 0, shown[2] = {};
  for (int r = 0; r < rows; r++)
    for (int k = 0; k < 2; k++) {
      const std::vector<Q2CtfRow>& side = b.sides[static_cast<size_t>(k)];
      if (r != shown[k] || r >= static_cast<int>(side.size())) continue;
      const Q2CtfRow& p = side[static_cast<size_t>(r)];
      const int x = k * kColumn, y = kFirstRow + r * kRowHeight;
      std::string row = ctf_row(p, x, y);
      if (p.carries != 0) row += text("xv %d yv %d picn sbfctf%d ", x + 56, y, p.carries);
      if (!fits(row)) continue;
      shown[k] = r + 1;
      lowest = r;
    }
  int y = kFirstRow + (lowest + 2) * kRowHeight;
  if (!b.watching.empty() && fits(text("xv 0 yv %d string2 \"Spectators\" ", y))) {
    for (size_t n = 0; n < b.watching.size(); n++) {
      if (n % 2 == 0) y += kRowHeight;
      if (!fits(ctf_row(b.watching[n], n % 2 == 0 ? 0 : kColumn, y))) break;
    }
  }
  for (int k = 0; k < 2; k++) {  // past the limit kept for this: a client keeps a little more
    const int left = static_cast<int>(b.sides[static_cast<size_t>(k)].size()) - shown[k];
    const std::string more = text("xv %d yv %d string \"..and %d more\" ", k * kColumn + 8,
                                  kFirstRow + shown[k] * kRowHeight, left);
    if (left > 0 && out.size() + more.size() <= most_more) out += more;
  }
  return out;
}

}  // namespace shooters_edge::hud
