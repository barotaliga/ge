// engine/hud/scoreboard.hpp: the rows' order (by score, stable, spectators at -999), the teams'
// totals, pings, keys and order (the trading pass, ties included), the local team and the sticky
// compact flag.
//
// ge:summary Tests the scoreboard model: row order, team totals and order, local team, compact flag
// ge:keywords test hud scoreboard order_rows sum_teams team_key local_team spectator ping tie
// ge:skill ui testing
#include "hud/scoreboard.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::hud;

namespace {

ScoreRow player(std::string name, int score, std::string team = "", int ping = 0) {
  ScoreRow r;
  r.name = std::move(name);
  r.score = score;
  r.team = std::move(team);
  r.ping_ms = ping;
  return r;
}

ScoreRow watcher(std::string name, std::string team = "") {
  ScoreRow r = player(std::move(name), 0, std::move(team));
  r.spectator = true;
  return r;
}

std::vector<size_t> ordered(const std::vector<ScoreRow>& rows) {
  std::vector<size_t> order;
  order_rows(rows, order);
  return order;
}

std::vector<TeamSummary> summed(const std::vector<ScoreRow>& rows) {
  std::vector<TeamSummary> teams;
  sum_teams(rows, teams);
  return teams;
}

}  // namespace

TEST(rows_go_by_score_highest_first) {
  const std::vector<ScoreRow> rows{player("a", 3), player("b", 10), player("c", -2),
                                   player("d", 7)};
  CHECK(ordered(rows) == (std::vector<size_t>{1, 3, 0, 2}));
}

TEST(equal_scores_keep_slot_order) {
  const std::vector<ScoreRow> rows{player("a", 5), player("b", 9), player("c", 5), player("d", 5)};
  CHECK(ordered(rows) == (std::vector<size_t>{1, 0, 2, 3}));
}

TEST(spectators_rank_at_minus_999) {
  // Spectators after everyone above -999, in slot order; a -999 player keeps slot order with them;
  // a player below -999 comes last.
  const std::vector<ScoreRow> rows{watcher("s1"),     player("low", -1000), player("tie", -999),
                                   player("p", -998), watcher("s2"),        player("q", 0)};
  CHECK(ordered(rows) == (std::vector<size_t>{5, 3, 0, 2, 4, 1}));
  CHECK(rank_of(rows[0]) == kSpectatorRank);
  CHECK(rank_of(rows[2]) == -999);
}

TEST(every_row_is_listed_once) {
  CHECK(ordered({}).empty());
  const std::vector<ScoreRow> rows{watcher("s"), watcher("t")};
  CHECK(ordered(rows) == (std::vector<size_t>{0, 1}));
}

TEST(team_totals_and_pings) {
  const std::vector<ScoreRow> rows{player("a", 4, "red", 50), player("b", 6, "red", 81),
                                   player("c", 1, "blue", 20), player("d", -3, "red", 10)};
  const auto teams = summed(rows);
  CHECK(teams.size() == 2);
  CHECK(teams[0].key == "red");
  CHECK(teams[0].score == 7);
  CHECK(teams[0].players == 3);
  CHECK(teams[0].ping_low == 10);
  CHECK(teams[0].ping_high == 81);
  CHECK(teams[0].ping_mean == 47);  // 141 / 3, the fraction dropped
  CHECK(teams[1].key == "blue");
  CHECK(teams[1].ping_low == 20 && teams[1].ping_mean == 20 && teams[1].ping_high == 20);
}

TEST(a_fresh_summary_starts_at_999_and_0) {
  const TeamSummary t;
  CHECK(t.ping_low == 999 && t.ping_mean == 999 && t.ping_high == 0);
  CHECK(t.score == 0 && t.players == 0 && !t.local);
}

TEST(who_counts_toward_a_team) {
  // Spectators, nameless rows and teamless rows add nothing.
  const std::vector<ScoreRow> rows{watcher("s", "red"), player("", 50, "red"), player("x", 50, ""),
                                   player("a", 2, "red")};
  const auto teams = summed(rows);
  CHECK(teams.size() == 1);
  CHECK(teams[0].score == 2 && teams[0].players == 1);
  CHECK(!on_a_team(rows[0]) && !on_a_team(rows[1]) && !on_a_team(rows[2]) && on_a_team(rows[3]));
}

TEST(teams_are_known_by_their_first_16_bytes_case_kept) {
  const std::vector<ScoreRow> rows{player("a", 1, "0123456789abcdefXX"),
                                   player("b", 2, "0123456789abcdefYY"), player("c", 4, "Red"),
                                   player("d", 8, "red")};
  const auto teams = summed(rows);
  CHECK(teams.size() == 3);
  CHECK(team_key("0123456789abcdefXX") == "0123456789abcdef");
  CHECK(team_key("short") == "short");
  // red 8, Red 4, the long one 3.
  CHECK(teams[0].key == "red" && teams[1].key == "Red");
  CHECK(teams[2].key == "0123456789abcdef" && teams[2].score == 3 && teams[2].players == 2);
}

TEST(teams_first_listed_where_their_first_row_is) {
  // Equal totals never trade: first-listed order stands.
  const std::vector<ScoreRow> rows{player("a", 5, "c"), player("b", 5, "a"), player("c", 5, "b")};
  const auto teams = summed(rows);
  CHECK(teams[0].key == "c" && teams[1].key == "a" && teams[2].key == "b");
}

TEST(team_order_is_the_trading_pass_not_a_stable_sort) {
  // First listed: A 1, B 1, C 2. Place 0: B ties A (no trade), C beats A, so C and A trade:
  // C, B, A. Place 1: A ties B. Result C, B, A, where a stable sort gives C, A, B.
  const std::vector<ScoreRow> rows{player("a", 1, "A"), player("b", 1, "B"), player("c", 2, "C")};
  const auto teams = summed(rows);
  CHECK(teams[0].key == "C" && teams[1].key == "B" && teams[2].key == "A");
}

TEST(team_order_trades_more_than_once_per_place) {
  // First listed: A 1, B 3, C 2, D 5. Place 0: B trades with A (B, A, C, D), then D with B
  // (D, A, C, B). Place 1: C beats A (D, C, A, B), then B beats C (D, B, A, C). Place 2: C beats A.
  const std::vector<ScoreRow> rows{player("a", 1, "A"), player("b", 3, "B"), player("c", 2, "C"),
                                   player("d", 5, "D")};
  const auto teams = summed(rows);
  CHECK(teams[0].key == "D" && teams[1].key == "B" && teams[2].key == "C" && teams[3].key == "A");
}

TEST(the_local_team_is_marked) {
  std::vector<ScoreRow> rows{player("a", 1, "red"), player("b", 2, "blue"), player("c", 3, "red")};
  rows[1].local = true;
  auto teams = summed(rows);
  CHECK(local_team(rows) == std::optional<std::string_view>("blue"));
  for (const TeamSummary& t : teams) CHECK(t.local == (t.key == "blue"));

  // A local row that does not count (no name) still marks its team, by the cut key.
  rows[1].local = false;
  rows.push_back(player("", 0, "red-and-more-than-16"));
  rows.push_back(player("e", 1, "red-and-more-than-16-too"));
  rows[3].local = true;
  teams = summed(rows);
  size_t marked = 0;
  for (const TeamSummary& t : teams) {
    marked += t.local;
    if (t.local) CHECK(t.key == "red-and-more-tha");
  }
  CHECK(marked == 1);
}

TEST(a_spectating_or_missing_local_row_marks_no_team) {
  std::vector<ScoreRow> rows{player("a", 1, "red"), watcher("me", "red")};
  CHECK(!local_team(rows));
  rows[1].local = true;
  CHECK(!local_team(rows));
  for (const TeamSummary& t : summed(rows)) CHECK(!t.local);
}

TEST(compact_spacing_is_sticky) {
  Scoreboard board;
  CHECK(!board.compact());
  board.rows.push_back(player("a", 1));
  board.overflowed();
  CHECK(board.compact());
  board.rows.clear();  // players left: the board stays compact
  CHECK(board.compact());
}

TEST(the_order_reuses_its_vector) {
  const std::vector<ScoreRow> rows{player("a", 1), player("b", 2)};
  std::vector<size_t> order(8, 99);
  order_rows(rows, order);
  CHECK(order == (std::vector<size_t>{1, 0}));
}
