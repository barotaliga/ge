// The scoreboard model's queries: the rows' order, the teams' totals and their order.
//
// ge:summary The scoreboard model's row order, team totals, team order and local mark
// ge:keywords hud scoreboard order_rows sum_teams team_key local_team rank_of on_a_team
// ge:skill ui
// ge:test tests/hud_scoreboard_test.cpp
#include "hud/scoreboard.hpp"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <utility>

namespace ge::hud {

int rank_of(const ScoreRow& row) { return row.spectator ? kSpectatorRank : row.score; }

bool on_a_team(const ScoreRow& row) {
  return !row.spectator && !row.name.empty() && !row.team.empty();
}

std::string_view team_key(std::string_view team) { return team.substr(0, kTeamKeyBytes); }

std::optional<std::string_view> local_team(std::span<const ScoreRow> rows) {
  for (const ScoreRow& row : rows)
    if (row.local) return row.spectator ? std::nullopt : std::optional(team_key(row.team));
  return std::nullopt;
}

void order_rows(std::span<const ScoreRow> rows, std::vector<size_t>& order) {
  order.resize(rows.size());
  std::iota(order.begin(), order.end(), size_t{0});
  const auto higher = [rows](size_t a, size_t b) { return rank_of(rows[a]) > rank_of(rows[b]); };
  std::stable_sort(order.begin(), order.end(), higher);
}

namespace {

// The team with `key`, added at the end when it is new.
TeamSummary& team_for(std::vector<TeamSummary>& teams, std::string_view key) {
  for (TeamSummary& t : teams)
    if (t.key == key) return t;
  TeamSummary& t = teams.emplace_back();
  t.key.assign(key);
  return t;
}

// For each place in turn, any later team with a strictly higher total trades with the team there.
void rank_teams(std::vector<TeamSummary>& teams) {
  for (auto held = teams.begin(); held != teams.end(); ++held)
    std::for_each(std::next(held), teams.end(), [&](TeamSummary& rival) {
      if (rival.score > held->score) std::swap(*held, rival);
    });
}

}  // namespace

void sum_teams(std::span<const ScoreRow> rows, std::vector<TeamSummary>& teams) {
  teams.clear();
  // The ping total per team rides in ping_mean until every row is in.
  for (const ScoreRow& row : rows) {
    if (!on_a_team(row)) continue;
    TeamSummary& t = team_for(teams, team_key(row.team));
    if (t.players == 0) t.ping_mean = 0;
    t.score += row.score;
    t.players += 1;
    t.ping_mean += row.ping_ms;
    t.ping_low = std::min(t.ping_low, row.ping_ms);
    t.ping_high = std::max(t.ping_high, row.ping_ms);
  }
  const std::optional<std::string_view> mine = local_team(rows);
  for (TeamSummary& t : teams) {
    t.ping_mean /= t.players;
    t.local = mine.has_value() && t.key == mine.value_or(std::string_view());
  }
  rank_teams(teams);
}

}  // namespace ge::hud
