// A MATCH'S TALLY AND REPORT (docs/accounts.md § The match report): what each player did
// over a match, read off the rules' world every frame, and the match's report (net/report.hpp)
// built from it when the match ends. The rules keep only the frags; the tally adds the rest by
// watching them: a player whose health falls to nothing died, one whose frags fall on the frame of
// that death killed themself, one whose frags fall while alive killed a team mate. A player who
// leaves before the end stays in the report with the time played.
//
// With `MatchTally::stats` (the game's weapon stats, server/match_stats.hpp) and
// `TallyFacts::stats` the report's columns are each seat's weapon stats, which the game reads into
// `TallySeat::stats` after `tally_frame` (`tally_stats`).
//
// The tally counts only while `counting` (a lobby's match, or always without a lobby); a frame
// that does not count, a map that changes or a clock that goes back (a restart) starts it again.
// `tally_end` builds the report once and holds the tally until the map changes or restarts. The
// match ends where its limit was reached (the time limit's moment, or the frag that reached the
// frag limit), not when the map changes after the intermission the rules hold the scores up for.
//
//   tally_frame(t, world, counting, accounts)   once a frame, after the rules
//   tally_end(t, world, facts, out) -> false    when nothing was counted
//   match_mode(teamplay, coop, seats)      "1on1", "ffa", "2on2", "4on4" or "coop"
//   board_mode(word, seats)                the same words for a server's own word ("duel": "1on1")
//   status_teams(status)                   the sides of a match that is on, from its players
//
// ge:summary A match's tally on any game's server (frags, deaths, suicides, team kills)
// ge:summary and its report at the end
// ge:keywords match-report match-tally qw-report deaths suicides team-kills match-mode
// ge:skill net shooter
// ge:test tests/shooters_edge_tally_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/report.hpp"
#include "net/status.hpp"
#include "shooter/aim_spread.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/server/match_stats.hpp"
#include "shooters_edge/server/rules_world.hpp"

namespace shooters_edge::net {

// One player's part so far.
struct TallySeat {
  std::string name, team;
  uint64_t account = 0;
  double since = 0;  // the rules' time the seat started counting, s
  double until = 0;  // the last frame seen, s
  int64_t base = 0;  // the seat's frags when it started counting
  int64_t frags = 0;
  int64_t deaths = 0, suicides = 0, team_kills = 0;
  int64_t ping_sum = 0, ping_n = 0, ping_min = 0, ping_max = 0;  // ms, each frame's ping
  int userid = 0;
  bool on = false, bot = false, alive = false;
  uint32_t unseen = 0;        // WorldClient::unseen_deaths, those counted
  server::PlayerStats stats;  // the weapon stats (server/match_stats.hpp), when the game reads them
  std::string flagged;        // the cheat check's verdict (qw_cheats.hpp), "" when clean
  ge::shooter::AimSpread aim;  // where its shots crossed the players (shooter/aim_spread.hpp)
};

struct MatchTally {
  MatchTally() = default;
  explicit MatchTally(const server::StatsGame* game_stats) : stats(game_stats) {}
  std::array<TallySeat, ge::shooter::kMaxClients> seats{};
  std::vector<TallySeat> left;  // players who left before the end
  std::string map;
  double start = 0;   // the rules' time counting started, s
  double last = 0;    // the last frame's, s
  double scored = 0;  // the last frame any player's frags changed, s
  bool counting = false;
  bool ended = false;  // reported: held until the map changes or restarts
  int32_t ids = 0;     // the seats started this match: each seat's stats id (rivals) is the next
  // The game's weapon stats' columns (Quake's `qw_stats_game()`); null: the report has none.
  const server::StatsGame* stats = nullptr;
};

// What the game knows of the match that the world does not say.
struct TallyFacts {
  std::string mode;                     // match_mode's
  double fraglimit = 0, timelimit = 0;  // the rules' (timelimit in minutes; 0 none)
  bool teams = false;
  bool stopped = false;  // the map stopped on an error
  bool stats = false;    // the seats' weapon stats were read: the report's columns
};

const char* match_mode(bool teamplay, bool coop, int seats);
// The mode the boards and the hub's filters name for a server's own word of `seats` places:
// "duel", "tournament" and "1on1-midair" are "1on1"; "team" and "tdm" are "2on2" of four places and
// "4on4" of eight, and stay as they are of any other number; a word they do not know stays whole.
std::string board_mode(std::string_view word, int seats);
// The teams of a status record off its players' own (`StatusPlayer::team`), each with its players'
// scores together, in the order they are met; who watches is on none.
void status_teams(ge::net::Status& st);

void tally_frame(MatchTally& t, const shooters_edge::server::RulesWorld& w, bool counting,
                 const std::array<uint64_t, ge::shooter::kMaxClients>& accounts);

// A seat the cheat check put out (qw_cheats.hpp): its verdict kept for the report's
// `flagged`, which a master that trusts the server turns into a ban (docs/accounts.md § Bans).
// Nothing for a seat not counting or a match already reported.
void tally_flag(MatchTally& t, int slot, const std::string& verdict);

// The seats `aim_spread_frame` samples into: those counting now, null for the rest.
std::array<ge::shooter::AimSpread*, ge::shooter::kMaxClients> tally_aims(MatchTally& t);

// The report's last column, every seat's aim spread (shooter/aim_spread.hpp) in thousandths of
// a half-box, -1 with too few samples: a bot-likeness number to read, never a verdict.
inline constexpr const char* kAimSpreadColumn = "aim_spread_min";

// The seats `stats_frame` reads into: those counting now, null for the rest.
std::array<server::PlayerStats*, ge::shooter::kMaxClients> tally_stats(MatchTally& t);

bool tally_end(MatchTally& t, const shooters_edge::server::RulesWorld& w, const TallyFacts& facts,
               ge::net::MatchReport& out);
// The match so far, for the stats words (`stats`, `teamstats`): every player counted yet with the
// stats' columns, unsorted; false when no match is counting (the warmup, or one already reported).
bool tally_so_far(const MatchTally& t, double now, bool teams, ge::net::MatchReport& out);
// A player's stats words (`stats`, `teamstats`, `laststats`: server/match_stats.hpp `stats_words`)
// answered off the match counting now (`tally`) and the last one's report (`last`, no players:
// none), for `slot` on `w`; false for any other line or a tally with no stats.
bool tally_stats_words(const MatchTally& tally, const ge::net::MatchReport& last,
                       const shooters_edge::server::RulesWorld& w, int slot, bool teams,
                       const std::string& line, std::string& out);

}  // namespace shooters_edge::net
