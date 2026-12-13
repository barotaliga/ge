// THE SCOREBOARD MODEL: what a match's board lists, in what order, and the teams' summary, for any
// game with players and scores. The game fills one row per player in its server's slot order and
// draws the board itself (its columns, words, pictures, spacing and clock strip); this file owns
// only the facts the drawing reads, so every game orders and totals its board the same way.
//
// Rows: listed by score, highest first; equal scores keep slot order. A spectator ranks as
// `kSpectatorRank` (-999), so spectators come after every player above it, beside any player who
// scored exactly that, and before anyone below it. The order is a list of slot positions.
//
// Teams: a row counts toward a team when it is not a spectator and both its name and its team are
// set. A team is known by its team text's first `kTeamKeyBytes` (16) bytes, compared exactly. Teams
// appear where their first counted row is, then are put in order by a pass that, for each place in
// turn, trades the team there with any later team whose score total is strictly higher; equal
// totals never trade, but a trade can carry an equal team past another, so this is NOT a stable
// sort and the boards' pictures depend on exactly this order. Ping figures start at 999 (low, mean)
// and 0 (high); the mean is the total over the count, whole-number division. The local player's
// team is the team key of the row marked local, unless that row is a spectator; every team with
// that key is marked, whether or not the local row itself counted.
//
// The board keeps one fact across frames: whether it has gone compact (the game found the rows ran
// past their space). Once compact it stays compact for the board's life.
//
// Each query fills a vector the caller keeps; `order_rows` allocates nothing once it has grown.
//
// ge:summary The scoreboard model any game draws: rows by score, spectators last, team totals in order
// ge:keywords hud scoreboard score-board scores rows ranking standings team-summary teams ping
// ge:keywords spectator local-team compact order_rows sum_teams team_key frags board
// ge:skill ui
// ge:test tests/hud_scoreboard_test.cpp
#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::hud {

// The score a spectator is ranked by.
inline constexpr int kSpectatorRank = -999;
// The bytes of a row's team text that name its team.
inline constexpr size_t kTeamKeyBytes = 16;
// Where a team's lowest and mean ping start before any player is counted, and its highest.
inline constexpr int kPingLowStart = 999;
inline constexpr int kPingHighStart = 0;

// One player, at its slot's position in the board's rows. A game keeps whatever else it draws
// (colours, a face) beside it, by the same position.
struct ScoreRow {
  std::string name;
  int score = 0;     // whole, may be negative
  int ping_ms = 0;   // whole milliseconds
  int loss_pct = 0;  // whole percent, 0..100
  int minutes = 0;   // whole minutes on the server
  std::string team;  // empty: no team
  bool spectator = false;
  bool local = false;  // the player this client is
};

// The map's clock, for the strip a game may draw under its board.
struct BoardClock {
  int minutes = 0;
  int seconds = 0;
};

struct TeamSummary {
  std::string key;  // the team text's first kTeamKeyBytes bytes
  int score = 0;    // its players' scores summed
  int players = 0;
  int ping_low = kPingLowStart;
  int ping_mean = kPingLowStart;
  int ping_high = kPingHighStart;
  bool local = false;  // the local player's team
};

class Scoreboard {
 public:
  std::vector<ScoreRow> rows;  // slot order
  bool teamplay = false;
  BoardClock clock;

  // The game found the rows ran past their space: from now on the board is compact.
  void overflowed() { compact_ = true; }
  bool compact() const { return compact_; }

 private:
  bool compact_ = false;
};

// The score a row is ranked by: its own, or kSpectatorRank for a spectator.
int rank_of(const ScoreRow& row);
// Whether a row adds to a team: not a spectator, a name and a team.
bool on_a_team(const ScoreRow& row);
// The part of a team text that names the team.
std::string_view team_key(std::string_view team);
// The team key of the local row when it plays, else none.
std::optional<std::string_view> local_team(std::span<const ScoreRow> rows);

// `order` becomes every row's position, listed as the board lists them.
void order_rows(std::span<const ScoreRow> rows, std::vector<size_t>& order);
// `teams` becomes the teams' summaries, listed as the board lists them, the local one marked.
void sum_teams(std::span<const ScoreRow> rows, std::vector<TeamSummary>& teams);

}  // namespace ge::hud
